local ok_cvar, cvar = pcall(require, "hltypes.engine.cvar")
if not ok_cvar then
	cvar = nil
end

local ok_cmd, cmd = pcall(require, "hltypes.engine.cmd")
if not ok_cmd then
	cmd = nil
end

local USERINFO_CVARS = {
	name = true,
	model = true,
	topcolor = true,
	bottomcolor = true,
	cl_logofile = true,
	cl_logocolor = true,
}

local function sanitize_cmd_arg(value)
	return tostring(value or ""):gsub('["\r\n;]', "")
end

local function set_cvar_value(name, value)
	if not name or name == "" then
		return
	end

	if USERINFO_CVARS[name] then
		local clean
		if name == "topcolor" or name == "bottomcolor" then
			clean = tostring(math.floor((tonumber(value) or 0) + 0.5))
		else
			clean = sanitize_cmd_arg(value)
		end

		if cmd then
			pcall(cmd.client, string.format('%s "%s"\n', name, clean))
		end
		if cvar then
			pcall(cvar.set, name, clean)
		end
		return
	end

	if not cvar then
		return
	end

	local num = tonumber(value)
	if num ~= nil then
		pcall(cvar.setValue, name, num)
	else
		pcall(cvar.set, name, tostring(value or ""))
	end
end

local function get_cvar_float(name, default)
	if not cvar or not name or name == "" then
		return default or 0
	end
	local ok, val = pcall(cvar.getFloat, name)
	if ok and type(val) == "number" then
		return val
	end
	return default or 0
end

local function get_cvar_string(name, default)
	if not cvar or not name or name == "" then
		return default or ""
	end
	local ok, val = pcall(cvar.getString, name)
	if ok and val ~= nil then
		return tostring(val)
	end
	return default or ""
end

local function get_cvar_bool(name)
	return get_cvar_float(name, 0) ~= 0
end

function set_settings_status(document, text)
	if not document then
		return
	end
	local status = document:GetElementById("settings_status")
	if status then
		status.inner_rml = tostring(text or "")
	end
end

function mark_settings_dirty(document)
	set_settings_status(document, "")
end

function ensure_toggle_switch(container, on_change)
	if not container then
		return nil
	end

	local btn = nil
	if container:GetAttribute("data-init") ~= "1" then
		container:SetAttribute("data-init", "1")
		container.inner_rml = '<div class="tgl-btn"><span class="label-off">OFF</span><span class="label-on">ON</span></div>'
		btn = container.first_child
		container:AddEventListener("click", function(event, element, doc)
			local checked = element:GetAttribute("data-checked") == "1"
			set_toggle_state(element, not checked)
			mark_settings_dirty(doc)
			if on_change then
				on_change(element, not checked, doc)
			end
		end)
	else
		btn = container.first_child
	end

	return btn
end

function set_toggle_state(container, checked)
	if not container then
		return
	end
	local is_checked = checked and true or false
	container:SetAttribute("data-checked", is_checked and "1" or "0")
	local btn = container.first_child
	if btn then
		btn:SetClass("is-checked", is_checked)
	end
end

function get_toggle_state(container)
	if not container then
		return false
	end
	return container:GetAttribute("data-checked") == "1"
end

local function infer_decimals(element)
	local explicit = element:GetAttribute("decimals")
	if explicit ~= nil and explicit ~= "" then
		local n = tonumber(explicit)
		if n and n >= 0 then
			return math.floor(n)
		end
	end

	local step = tostring(element:GetAttribute("step") or "1")
	local frac = step:match("%.(%d+)$")
	if frac then
		return #frac
	end
	return 0
end

local function format_number(val, decimals)
	if decimals <= 0 then
		return tostring(math.floor(val + 0.5))
	end
	return string.format("%." .. decimals .. "f", val)
end

local function get_slider_value(element)
	if not element then
		return 0
	end
	local data_val = tonumber(element:GetAttribute("data-value"))
	if data_val ~= nil then
		return data_val
	end
	local range_el = element.first_child and element.first_child.first_child
	if range_el and Element and Element.As and Element.As.ElementFormControlInput then
		local input = Element.As.ElementFormControlInput(range_el)
		if input then
			return tonumber(input.value) or 0
		end
	end
	return 0
end

local function update_checkbox(element)
	ensure_toggle_switch(element)
	local convar = element:GetAttribute("cvar")
	local negate = element:GetAttribute("negate") == "1"
	local checked
	if negate then
		checked = get_cvar_float(convar, 0.022) < 0
	else
		checked = get_cvar_bool(convar)
	end
	set_toggle_state(element, checked)
end

local function apply_checkbox(element)
	local convar = element:GetAttribute("cvar")
	if not convar or convar == "" then
		return
	end
	local checked = get_toggle_state(element)
	if element:GetAttribute("negate") == "1" then
		local cur = math.abs(get_cvar_float(convar, 0.022))
		if cur < 0.00001 then
			cur = 0.022
		end
		set_cvar_value(convar, checked and -cur or cur)
	else
		set_cvar_value(convar, checked and 1 or 0)
	end
end

local function sync_slider_readout(element, val)
	local decimals = infer_decimals(element)
	local text = format_number(val, decimals)
	element:SetAttribute("data-value", tostring(val))

	local wrap = element.first_child
	if not wrap then
		return
	end
	local range_el = wrap.first_child
	local readout_el = wrap.last_child
	if readout_el and readout_el ~= range_el then
		if element:GetAttribute("editable") == "1" and Element and Element.As and Element.As.ElementFormControlInput then
			local text_input = Element.As.ElementFormControlInput(readout_el)
			if text_input then
				text_input.value = text
			end
		else
			readout_el.inner_rml = text
		end
	end
end

local function update_slider(element)
	local convar = element:GetAttribute("cvar")
	local val = get_cvar_float(convar, 0)
	local min_val = tonumber(element:GetAttribute("min")) or 0
	local max_val = tonumber(element:GetAttribute("max")) or 1
	local step_val = element:GetAttribute("step") or "1"
	local editable = element:GetAttribute("editable") == "1"

	if element:GetAttribute("data-init") ~= "1" then
		element:SetAttribute("data-init", "1")
		local doc = element.owner_document

		local wrap = doc:CreateElement("div")
		wrap = element:AppendChild(wrap)
		wrap:SetClass("slider-control", true)

		local range_el = doc:CreateElement("input")
		range_el = wrap:AppendChild(range_el)
		range_el:SetAttribute("type", "range")
		range_el:SetAttribute("min", tostring(min_val))
		range_el:SetAttribute("max", tostring(max_val))
		range_el:SetAttribute("step", tostring(step_val))
		range_el:SetAttribute("value", tostring(val))

		if editable then
			local text_el = doc:CreateElement("input")
			text_el = wrap:AppendChild(text_el)
			text_el:SetAttribute("type", "text")
			text_el:SetAttribute("maxlength", "8")
			text_el:SetClass("slider-value-input", true)

			text_el:AddEventListener("change", function(event, target_el, doc_ref)
				local txt_ctrl = Element.As.ElementFormControlInput(target_el)
				local parsed = txt_ctrl and tonumber(txt_ctrl.value)
				if parsed ~= nil then
					local clamped = math.max(min_val, math.min(max_val, parsed))
					local r_ctrl = Element.As.ElementFormControlInput(range_el)
					if r_ctrl then
						r_ctrl.value = tostring(clamped)
					end
					sync_slider_readout(element, parsed)
					mark_settings_dirty(doc_ref)
				else
					sync_slider_readout(element, get_slider_value(element))
				end
			end)
		else
			local span_el = doc:CreateElement("span")
			span_el = wrap:AppendChild(span_el)
			span_el:SetClass("slider-value", true)
		end

		range_el:AddEventListener("change", function(event, target_el, doc_ref)
			local r_ctrl = Element.As.ElementFormControlInput(target_el)
			local new_val = r_ctrl and tonumber(r_ctrl.value)
			if new_val ~= nil then
				sync_slider_readout(element, new_val)
				mark_settings_dirty(doc_ref)
				if convar == "topcolor" or convar == "bottomcolor" then
					update_playermodel_preview(doc_ref)
				end
			end
		end)
	end

	local wrap = element.first_child
	local range_el = wrap and wrap.first_child
	if range_el and Element and Element.As and Element.As.ElementFormControlInput then
		local r_ctrl = Element.As.ElementFormControlInput(range_el)
		if r_ctrl then
			local clamped = math.max(min_val, math.min(max_val, val))
			r_ctrl.value = tostring(clamped)
		end
	end
	sync_slider_readout(element, val)
end

local function apply_slider(element)
	local convar = element:GetAttribute("cvar")
	if not convar or convar == "" then
		return
	end
	set_cvar_value(convar, get_slider_value(element))
end

local function update_textinput(element)
	local convar = element:GetAttribute("cvar")
	local val = get_cvar_string(convar, "")

	if element:GetAttribute("data-init") ~= "1" then
		element:SetAttribute("data-init", "1")
		local doc = element.owner_document
		local input = doc:CreateElement("input")
		input = element:AppendChild(input)
		input:SetAttribute("type", "text")

		local placeholder = element:GetAttribute("placeholder")
		if placeholder and placeholder ~= "" then
			input:SetAttribute("placeholder", placeholder)
		end
		local maxlength = element:GetAttribute("maxlength")
		if maxlength and maxlength ~= "" then
			input:SetAttribute("maxlength", maxlength)
		end

		input:AddEventListener("change", function(event, target_el, doc_ref)
			mark_settings_dirty(doc_ref)
		end)
	end

	local input_el = element.first_child
	if input_el and Element and Element.As and Element.As.ElementFormControlInput then
		local ctrl = Element.As.ElementFormControlInput(input_el)
		if ctrl then
			ctrl.value = val
		end
	end
end

local function apply_textinput(element)
	local convar = element:GetAttribute("cvar")
	if not convar or convar == "" then
		return
	end
	local input_el = element.first_child
	if input_el and Element and Element.As and Element.As.ElementFormControlInput then
		local ctrl = Element.As.ElementFormControlInput(input_el)
		if ctrl then
			local val = ctrl.value or ""
			if convar == "name" and val == "" then
				return
			end
			set_cvar_value(convar, val)
		end
	end
end

local function update_combobox(element)
	if not element then
		return
	end
	local convar = element:GetAttribute("cvar")
	if not convar or convar == "" then
		return
	end

	if element:GetAttribute("data-init") ~= "1" then
		element:SetAttribute("data-init", "1")
		element:AddEventListener("change", function(event, target_el, doc_ref)
			mark_settings_dirty(doc_ref)
			if convar == "model" then
				update_playermodel_preview(doc_ref)
			elseif convar == "cl_logofile" or convar == "cl_logocolor" then
				update_spray_preview(doc_ref)
			end
		end)
	end

	local val = get_cvar_string(convar, ""):lower()
	local options = element:GetElementsByTagName("option")
	local matched = nil
	for i = 1, #options do
		local opt = options[i]
		local opt_val = (opt:GetAttribute("value") or opt.inner_rml or ""):lower()
		if opt_val == val then
			matched = i
			break
		end
	end

	if matched and Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(element)
		if sel then
			sel.selection = matched
		end
	end
end

local function apply_combobox(element)
	local convar = element:GetAttribute("cvar")
	if not convar or convar == "" then
		return
	end
	if Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(element)
		if sel and sel.value and sel.value ~= "" then
			set_cvar_value(convar, sel.value)
		end
	end
end

function update_playermodel_preview(document)
	if not document then
		return
	end

	local model_el = document:GetElementById("playermodel")
	if not model_el then
		return
	end

	local model_name = ""
	local model_select = document:GetElementById("model_select")
	if model_select and Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(model_select)
		if sel and sel.value and sel.value ~= "" then
			model_name = sel.value
		end
	end
	if model_name == "" then
		model_name = get_cvar_string("model", "gordon")
	end
	if model_name == "" then
		model_name = "gordon"
	end

	local top_val = math.floor(get_cvar_float("topcolor", 30) + 0.5)
	local bottom_val = math.floor(get_cvar_float("bottomcolor", 6) + 0.5)

	local top_el = document:GetElementById("topcolor")
	if top_el and top_el:GetAttribute("data-init") == "1" then
		top_val = math.floor(get_slider_value(top_el) + 0.5)
	end

	local bottom_el = document:GetElementById("bottomcolor")
	if bottom_el and bottom_el:GetAttribute("data-init") == "1" then
		bottom_val = math.floor(get_slider_value(bottom_el) + 0.5)
	end

	model_el:SetAttribute("src", string.format("models/player/%s/%s.mdl", model_name, model_name))
	model_el:SetAttribute("topcolor", tostring(top_val))
	model_el:SetAttribute("bottomcolor", tostring(bottom_val))
end

function update_spray_preview(document)
	if not document then
		return
	end

	local spray_el = document:GetElementById("spray_preview")
	if not spray_el then
		return
	end

	local logo_name = ""
	local logo_select = document:GetElementById("logo_select")
	if logo_select and Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(logo_select)
		if sel and sel.value and sel.value ~= "" then
			logo_name = sel.value
		end
	end
	if logo_name == "" then
		logo_name = get_cvar_string("cl_logofile", "")
	end

	if logo_name == "" then
		spray_el:SetClass("is-hidden", true)
		return
	end

	local color_name = ""
	local color_select = document:GetElementById("logo_color_select")
	if color_select and Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(color_select)
		if sel and sel.value and sel.value ~= "" then
			color_name = sel.value
		end
	end
	if color_name == "" then
		color_name = get_cvar_string("cl_logocolor", "Orange")
	end
	if color_name == "" then
		color_name = "Orange"
	end

	spray_el:SetClass("is-hidden", false)
	spray_el:SetAttribute("src", string.format("spray://%s/%s", color_name, logo_name))
end

function update_gsx_button(document)
	if not document then
		return
	end
	local btn = document:GetElementById("gsxbutton")
	if not btn then
		return
	end

	local has_gsx = false
	if cvar and cvar.find then
		local ok, ptr = pcall(cvar.find, "gsx_version")
		has_gsx = ok and ptr ~= nil
	end
	btn:SetClass("is-hidden", not has_gsx)
end

local update_handlers = {
	["cvar-checkbox"] = update_checkbox,
	["cvar-string"] = update_textinput,
	["cvar-slider"] = update_slider,
	["select"] = update_combobox,
}

local apply_handlers = {
	["cvar-checkbox"] = apply_checkbox,
	["cvar-string"] = apply_textinput,
	["cvar-slider"] = apply_slider,
	["select"] = apply_combobox,
}

local tag_names = {
	"cvar-checkbox",
	"cvar-string",
	"cvar-slider",
	"select",
}

function update_all_cvars(document)
	if not document then
		return
	end
	for _, tname in ipairs(tag_names) do
		local handler = update_handlers[tname]
		if handler then
			for _, child_el in ipairs(document:GetElementsByTagName(tname)) do
				if child_el:GetAttribute("cvar") then
					handler(child_el)
				end
			end
		end
	end
	update_playermodel_preview(document)
	update_spray_preview(document)
end

function apply_all_cvars(document)
	if not document then
		return
	end
	for _, tname in ipairs(tag_names) do
		local handler = apply_handlers[tname]
		if handler then
			for _, child_el in ipairs(document:GetElementsByTagName(tname)) do
				if child_el:GetAttribute("cvar") then
					handler(child_el)
				end
			end
		end
	end
end
