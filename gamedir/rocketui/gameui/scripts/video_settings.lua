local ok_cmd, cmd = pcall(require, "hltypes.engine.cmd")
if not ok_cmd then
	cmd = nil
end

local orig_video = nil

local function is_widescreen(w, h)
	if not w or not h or h <= 0 then
		return false
	end
	return (w / h) > 1.45
end

local function set_select_options(select_el, items, selected_value)
	if not select_el or not Element or not Element.As or not Element.As.ElementFormControlSelect then
		return
	end
	local sel = Element.As.ElementFormControlSelect(select_el)
	if not sel then
		return
	end

	sel:RemoveAll()
	local target = tostring(selected_value or ""):lower()
	local match_idx = 1

	for i, item in ipairs(items) do
		sel:Add(item.label, item.value)
		if item.value:lower() == target then
			match_idx = i
		end
	end

	if #items > 0 then
		sel.selection = match_idx
	end
end

local function get_select_value(select_el, fallback)
	if not select_el or not Element or not Element.As or not Element.As.ElementFormControlSelect then
		return fallback
	end
	local sel = Element.As.ElementFormControlSelect(select_el)
	if sel and sel.value and sel.value ~= "" then
		return sel.value
	end
	return fallback
end

local function populate_resolution_list(document, want_wide, preferred_res)
	local res_el = document:GetElementById("video_resolution")
	if not res_el or not orig_video then
		return
	end

	local seen = {}
	local filtered = {}
	local all_modes = {}

	for _, mode in ipairs(orig_video.modes or {}) do
		local w = tonumber(mode.width) or 0
		local h = tonumber(mode.height) or 0
		if w > 0 and h > 0 then
			local label = string.format("%d x %d", w, h)
			if not seen[label] then
				seen[label] = true
				local entry = { label = label, value = label }
				table.insert(all_modes, entry)
				if is_widescreen(w, h) == want_wide then
					table.insert(filtered, entry)
				end
			end
		end
	end

	local list = (#filtered > 0) and filtered or all_modes
	local target = preferred_res or string.format("%d x %d", orig_video.width, orig_video.height)

	local found = false
	for _, item in ipairs(list) do
		if item.value == target then
			found = true
			break
		end
	end
	if not found and orig_video.width > 0 and orig_video.height > 0 then
		if is_widescreen(orig_video.width, orig_video.height) == want_wide or #list == 0 then
			table.insert(list, { label = target, value = target })
		end
	end

	set_select_options(res_el, list, target)
end

local function set_video_controls_disabled(document, disabled)
	for _, id in ipairs({ "video_renderer", "video_aspect", "video_resolution" }) do
		local el = document:GetElementById(id)
		if el and Element and Element.As and Element.As.ElementFormControl then
			local ctrl = Element.As.ElementFormControl(el)
			if ctrl then
				ctrl.disabled = disabled
			end
		end
	end
end

function populate_video_settings(document)
	if not document then
		return
	end

	local info = (type(rocketui_get_video_info) == "function") and rocketui_get_video_info() or nil
	local notice = document:GetElementById("video_notice")

	if not info then
		orig_video = nil
		set_video_controls_disabled(document, true)
		if notice then
			notice.inner_rml = "Video mode info unavailable in this environment."
		end
		ensure_toggle_switch(document:GetElementById("video_windowed"))
		ensure_toggle_switch(document:GetElementById("video_original_models"))
		ensure_toggle_switch(document:GetElementById("video_addons"))
		return
	end

	set_video_controls_disabled(document, false)
	if notice then
		notice.inner_rml = "* Changing renderer, resolution, window mode, or content options restarts the game."
	end

	orig_video = {
		width = tonumber(info.width) or 640,
		height = tonumber(info.height) or 480,
		bpp = tonumber(info.bpp) or 32,
		renderer = tostring(info.renderer or "gl"):lower(),
		windowed = info.windowed and true or false,
		hdmodels = info.hdmodels and true or false,
		addons = info.addons and true or false,
		modes = info.modes or {},
	}

	local renderer_el = document:GetElementById("video_renderer")
	if renderer_el then
		if renderer_el:GetAttribute("data-init") ~= "1" then
			renderer_el:SetAttribute("data-init", "1")
			renderer_el:AddEventListener("change", function(event, el, doc)
				mark_settings_dirty(doc)
			end)
		end
		set_select_options(renderer_el, {
			{ label = "Software", value = "software" },
			{ label = "OpenGL", value = "gl" },
			{ label = "D3D", value = "d3d" },
		}, orig_video.renderer)
	end

	local want_wide = is_widescreen(orig_video.width, orig_video.height)
	local aspect_el = document:GetElementById("video_aspect")
	if aspect_el then
		if aspect_el:GetAttribute("data-init") ~= "1" then
			aspect_el:SetAttribute("data-init", "1")
			aspect_el:AddEventListener("change", function(event, el, doc)
				mark_settings_dirty(doc)
				local wide = get_select_value(el, "normal") == "widescreen"
				local cur_res = get_select_value(doc:GetElementById("video_resolution"), "")
				populate_resolution_list(doc, wide, cur_res)
			end)
		end
		set_select_options(aspect_el, {
			{ label = "Normal (4:3)", value = "normal" },
			{ label = "Widescreen (16:9 / 16:10)", value = "widescreen" },
		}, want_wide and "widescreen" or "normal")
	end

	local res_el = document:GetElementById("video_resolution")
	if res_el and res_el:GetAttribute("data-init") ~= "1" then
		res_el:SetAttribute("data-init", "1")
		res_el:AddEventListener("change", function(event, el, doc)
			mark_settings_dirty(doc)
		end)
	end
	populate_resolution_list(document, want_wide, string.format("%d x %d", orig_video.width, orig_video.height))

	local win_el = document:GetElementById("video_windowed")
	ensure_toggle_switch(win_el)
	set_toggle_state(win_el, orig_video.windowed)

	local orig_models_el = document:GetElementById("video_original_models")
	ensure_toggle_switch(orig_models_el)
	set_toggle_state(orig_models_el, not orig_video.hdmodels)

	local addons_el = document:GetElementById("video_addons")
	ensure_toggle_switch(addons_el)
	set_toggle_state(addons_el, orig_video.addons)
end

function apply_video_settings(document)
	if not document or not orig_video or not cmd then
		return false
	end

	local new_renderer = get_select_value(document:GetElementById("video_renderer"), orig_video.renderer)
	local res_str = get_select_value(document:GetElementById("video_resolution"), "")
	local w_str, h_str = res_str:match("(%d+)%s*[xX]%s*(%d+)")
	local new_w = tonumber(w_str) or orig_video.width
	local new_h = tonumber(h_str) or orig_video.height
	local new_bpp = (orig_video.bpp > 0) and orig_video.bpp or 32

	local new_windowed = get_toggle_state(document:GetElementById("video_windowed"))
	local new_hdmodels = not get_toggle_state(document:GetElementById("video_original_models"))
	local new_addons = get_toggle_state(document:GetElementById("video_addons"))

	local changed = (new_w ~= orig_video.width)
		or (new_h ~= orig_video.height)
		or (new_renderer ~= orig_video.renderer)
		or (new_windowed ~= orig_video.windowed)
		or (new_hdmodels ~= orig_video.hdmodels)
		or (new_addons ~= orig_video.addons)

	if not changed then
		return false
	end

	pcall(cmd.client, string.format("_setvideomode %d %d %d\n", new_w, new_h, new_bpp))
	pcall(cmd.client, string.format(
		"_setrenderer %s %s %s %s\n",
		new_renderer,
		new_windowed and "windowed" or "fullscreen",
		new_hdmodels and "hdmodels" or "nohdmodels",
		new_addons and "addons" or "noaddons"
	))
	pcall(cmd.client, "_restart\n")

	orig_video.width = new_w
	orig_video.height = new_h
	orig_video.renderer = new_renderer
	orig_video.windowed = new_windowed
	orig_video.hdmodels = new_hdmodels
	orig_video.addons = new_addons
	return true
end
