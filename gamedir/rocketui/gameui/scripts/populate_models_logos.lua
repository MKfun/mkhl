function strip_bmp_extension(filename)
    return filename:gsub("%.[bB][mM][pP]$", "")
end

local function list_bmp_files(dir_path)
    local files = {}
    if lfs then
        for entry in lfs.dir(dir_path) do
            if entry ~= "." and entry ~= ".." then
                local attr = lfs.attributes(dir_path .. "/" .. entry)
                if attr and attr.mode == "file" and entry:match("%.[bB][mM][pP]$") then
                    table.insert(files, entry)
                end
            end
        end
        return files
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

function populate_logo_select(document, select_id)
local raw_el = document:GetElementById(select_id)
if not raw_el then
    return
    end

    raw_el.inner_rml = ""

    local files = list_bmp_files("valve/logos")
    print("files:", files, type(files))
    table.sort(files)

    local first_value = nil

    for _, fn in ipairs(files) do
        if fn ~= "" and fn:sub(1, 1) ~= "." then
            local base_name = strip_bmp_extension(fn)
            if not first_value then
                first_value = base_name
            end
                option = document:CreateElement("option")
                option = raw_el:AppendChild(option)
                option:SetAttribute("value", base_name)
                option.inner_rml = base_name

        end
    end

    if first_value then
        raw_el.attributes["value"] = first_value
    end
end

function strip_extension(name)
    local dot_pos = name:match("^.+()%.")
    if dot_pos then
        return name:sub(1, dot_pos - 1)
    end
    return name
end

function list_player_entries(dir_path)
    local entries = {}

    if lfs then
        for entry in lfs.dir(dir_path) do
            if entry ~= "" and entry:sub(1, 1) ~= "." then
                table.insert(entries, entry)
            end
        end
        return entries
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

function populate_model_select(document, select_id)
    local raw_el = document:GetElementById(select_id)
    if not raw_el then
        return
    end

    raw_el.inner_rml = ""

    local files = list_player_entries("valve/models/player")
    print("files:", files, type(files))
    table.sort(files)

    local first_value = nil

    for _, fn in ipairs(files) do
        if fn ~= "" and fn:sub(1, 1) ~= "." then
            local base_name = strip_extension(fn)
            if not first_value then
                first_value = base_name
            end
            option = document:CreateElement("option")
            option = raw_el:AppendChild(option)
            option:SetAttribute("value", base_name)
            option.inner_rml = base_name

        end
    end

    if first_value then
        raw_el.attributes["value"] = first_value
    end
end
