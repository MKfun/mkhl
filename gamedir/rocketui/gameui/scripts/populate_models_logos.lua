local function escape_rml(str)
	return tostring(str)
		:gsub("&", "&amp;")
		:gsub("<", "&lt;")
		:gsub(">", "&gt;")
		:gsub('"', "&quot;")
end

local function strip_bmp_extension(filename)
	return filename:gsub("%.[bB][mM][pP]$", "")
end

local function strip_extension(name)
	local dot_pos = name:match("^.+()%.")
	if dot_pos then
		return name:sub(1, dot_pos - 1)
	end
	return name
end

local function list_bmp_files_fallback(dir_path)
	local files = {}
	if lfs then
		local ok, iter, dir_obj = pcall(lfs.dir, dir_path)
		if ok then
			for entry in iter, dir_obj do
				if entry ~= "." and entry ~= ".." then
					local attr = lfs.attributes(dir_path .. "/" .. entry)
					if attr and attr.mode == "file" and entry:match("%.[bB][mM][pP]$") then
						table.insert(files, entry)
					end
				end
			end
			return files
		end
	end

	local cmd
	if package.config:sub(1, 1) == "\\" then
		cmd = 'dir /b "' .. dir_path:gsub("/", "\\") .. '\\*.bmp" 2>nul'
	else
		cmd = 'ls -1 "' .. dir_path .. '"/*.bmp 2>/dev/null'
	end

	local handle = io.popen(cmd)
	if handle then
		for line in handle:lines() do
			local name = line:match("([^/\\]+)$") or line
			name = name:gsub("[%r\n]+$", "")
			if name ~= "" and name:sub(1, 1) ~= "." then
				table.insert(files, name)
			end
		end
		handle:close()
	end

	return files
end

local function list_player_entries_fallback(dir_path)
	local entries = {}
	if lfs then
		local ok, iter, dir_obj = pcall(lfs.dir, dir_path)
		if ok then
			for entry in iter, dir_obj do
				if entry ~= "" and entry:sub(1, 1) ~= "." then
					table.insert(entries, entry)
				end
			end
			return entries
		end
	end

	local cmd
	if package.config:sub(1, 1) == "\\" then
		cmd = 'dir /b "' .. dir_path:gsub("/", "\\") .. '\\*.*" 2>nul'
	else
		cmd = 'ls -1 "' .. dir_path .. '" 2>/dev/null'
	end

	local handle = io.popen(cmd)
	if handle then
		for line in handle:lines() do
			local name = line:match("([^/\\]+)$") or line
			name = name:gsub("[%r\n]+$", "")
			if name ~= "" and name:sub(1, 1) ~= "." then
				table.insert(entries, name)
			end
		end
		handle:close()
	end

	return entries
end

local function populate_select(raw_el, names)
	if Element and Element.As and Element.As.ElementFormControlSelect then
		local sel = Element.As.ElementFormControlSelect(raw_el)
		if sel then
			sel:RemoveAll()
			for _, base_name in ipairs(names) do
				sel:Add(escape_rml(base_name), base_name)
			end
			if #names > 0 then
				sel.selection = 1
			end
			return
		end
	end

	local doc = raw_el.owner_document
	raw_el.inner_rml = ""
	for _, base_name in ipairs(names) do
		local option = doc:CreateElement("option")
		option = raw_el:AppendChild(option)
		option:SetAttribute("value", base_name)
		option.inner_rml = escape_rml(base_name)
	end
end

function populate_logo_select(document, select_id)
	if not document then
		return
	end
	local raw_el = document:GetElementById(select_id)
	if not raw_el then
		return
	end

	local files
	if type(rocketui_find_files) == "function" then
		files = rocketui_find_files("logos/*.bmp")
	else
		files = list_bmp_files_fallback("valve/logos")
	end

	local seen = {}
	local names = {}
	for _, fn in ipairs(files or {}) do
		if fn ~= "" and fn:sub(1, 1) ~= "." and fn:lower() ~= "remapped.bmp" then
			local base_name = strip_bmp_extension(fn)
			local key = base_name:lower()
			if base_name ~= "" and not seen[key] then
				seen[key] = true
				table.insert(names, base_name)
			end
		end
	end

	table.sort(names, function(a, b) return a:lower() < b:lower() end)
	populate_select(raw_el, names)
end

function populate_model_select(document, select_id)
	if not document then
		return
	end
	local raw_el = document:GetElementById(select_id)
	if not raw_el then
		return
	end

	local entries
	if type(rocketui_find_files) == "function" then
		entries = rocketui_find_files("models/player/*")
	else
		entries = list_player_entries_fallback("valve/models/player")
	end

	local seen = {}
	local names = {}
	local check_exists = type(rocketui_file_exists) == "function"

	for _, fn in ipairs(entries or {}) do
		if fn ~= "" and fn:sub(1, 1) ~= "." and fn:lower() ~= "remapped.bmp" then
			local base_name = strip_extension(fn)
			local key = base_name:lower()
			if base_name ~= "" and not seen[key] then
				local mdl_path = string.format("models/player/%s/%s.mdl", base_name, base_name)
				if not check_exists or rocketui_file_exists(mdl_path) then
					seen[key] = true
					table.insert(names, base_name)
				end
			end
		end
	end

	table.sort(names, function(a, b) return a:lower() < b:lower() end)
	populate_select(raw_el, names)
end
