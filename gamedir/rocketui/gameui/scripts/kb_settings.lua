local ok_cmd, cmd = pcall(require, "hltypes.engine.cmd")
if not ok_cmd then
    cmd = nil
end

local ok_input, input = pcall(require, "hltypes.engine.input")
if not ok_input then
    input = nil
end

local function escape_rml(str)
    return tostring(str)
    :gsub("&", "&amp;")
    :gsub("<", "&lt;")
    :gsub(">", "&gt;")
    :gsub('"', "&quot;")
end

local function read_path(path)
    local file = io.open(path, "rb")
    if not file then
        return nil
    end

    local content = file:read("*a")
    file:close()
    return content
end

local function get_game_directory()
    local ok, common = pcall(require, "hltypes.engine.common")
    if not ok or not common then
        return nil
    end

    local ok_dir, dir = pcall(function()
        return common.c_str(common.get_api().pfnGetGameDirectory())
    end)
    if ok_dir and dir and dir ~= "" then
        return dir
    end

    return nil
end

-- The engine resolves gfx/shell/* through its search paths, io.open
-- only sees the process working directory. Prefer rocketui_read_file (which
-- uses g_pFullFileSystem), then fall back to direct file reads.
local function read_game_file(rel_path)
    if type(rocketui_read_file) == "function" then
        local ok, content = pcall(rocketui_read_file, rel_path)
        if ok and content then
            return content
        end
    end

    local candidates = {}

    local game_dir = get_game_directory()
    if game_dir then
        table.insert(candidates, game_dir .. "/" .. rel_path)
    end

    table.insert(candidates, "valve/" .. rel_path)
    table.insert(candidates, rel_path)

    for _, path in ipairs(candidates) do
        local content = read_path(path)
        if content then
            return content
        end
    end

    return nil
end

local function read_file_to_buffer()
    return read_game_file("gfx/shell/kb_act.lst")
end

-- COM_ParseFile-style tokenizer: tokens may be quoted (and then contain
-- spaces) or bare. Only the first two tokens of a line are meaningful.
local function parse_line(line)
    local pos = 1

    local function next_token()
        while pos <= #line and line:sub(pos, pos):match("%s") do
            pos = pos + 1
        end
        if pos > #line then
            return nil
        end

        if line:sub(pos, pos) == '"' then
            local closing = line:find('"', pos + 1, true)
            if not closing then
                return nil
            end
            local token = line:sub(pos + 1, closing - 1)
            pos = closing + 1
            return token
        end

        local s, e = line:find("%S+", pos)
        if not s then
            return nil
        end
        pos = e + 1
        return line:sub(s, e)
    end

    return next_token(), next_token()
end

local function parse_categories()
    local text = read_file_to_buffer()
    if not text then
        return {}
    end

    local categories = {}
    local current = nil

    for line in text:gmatch("[^\r\n]+") do
        local trimmed = line:match("^%s*(.-)%s*$")
        if trimmed ~= "" and not trimmed:match("^//") then
            local key, label = parse_line(trimmed)
            if key and label then
                if key == "blank" then
                    -- Игнорируем декоративные разделители вида "======"
                    if not label:match("^=+$") then
                        current = {
                            title = label,
                            items = {},
                        }
                        table.insert(categories, current)
                    end
                else
                    -- На случай если команда встретится до первого заголовка
                    if not current then
                        current = {
                            title = "General",
                            items = {},
                        }
                        table.insert(categories, current)
                    end
                    table.insert(current.items, {
                        key = key,
                        label = label,
                    })
                end
            end
        end
    end

    return categories
end

-- RmlUI key identifiers -> engine key names accepted by bind/unbind.
-- Special keys use the canonical upper-case GoldSrc names (as written to
-- config.cfg), printable keys use the character itself.
local key_names = {}
do
    local ki = rmlui and rmlui.key_identifier
    if ki then
        local function map(id, name)
            if id ~= nil then
                key_names[id] = name
            end
        end

        for i = 0, 9 do
            map(ki[tostring(i)], tostring(i))
        end

        for i = 0, 25 do
            local letter = string.char(97 + i)
            map(ki[string.upper(letter)], letter)
        end

        map(ki.SPACE, "SPACE")
        map(ki.RETURN, "ENTER")
        map(ki.NUMPADENTER, "KP_ENTER")
        map(ki.TAB, "TAB")
        map(ki.BACK, "BACKSPACE")
        map(ki.CAPITAL, "CAPSLOCK")
        map(ki.PAUSE, "PAUSE")
        map(ki.LSHIFT, "SHIFT")
        map(ki.RSHIFT, "SHIFT")
        map(ki.LCONTROL, "CTRL")
        map(ki.RCONTROL, "CTRL")
        map(ki.LMENU, "ALT")
        map(ki.RMENU, "ALT")
        map(ki.INSERT, "INS")
        map(ki.DELETE, "DEL")
        map(ki.HOME, "HOME")
        map(ki.END, "END")
        map(ki.PRIOR, "PGUP")
        map(ki.NEXT, "PGDN")
        map(ki.UP, "UPARROW")
        map(ki.DOWN, "DOWNARROW")
        map(ki.LEFT, "LEFTARROW")
        map(ki.RIGHT, "RIGHTARROW")

        for i = 1, 12 do
            map(ki["F" .. i], "F" .. i)
        end

        map(ki.OEM_1, ";")
        map(ki.OEM_PLUS, "=")
        map(ki.OEM_COMMA, ",")
        map(ki.OEM_MINUS, "-")
        map(ki.OEM_PERIOD, ".")
        map(ki.OEM_2, "/")
        map(ki.OEM_3, "`")
        map(ki.OEM_4, "[")
        map(ki.OEM_5, "\\")
        map(ki.OEM_6, "]")
        map(ki.OEM_7, "'")

        map(ki.NUMPAD0, "KP_INS")
        map(ki.NUMPAD1, "KP_END")
        map(ki.NUMPAD2, "KP_DOWNARROW")
        map(ki.NUMPAD3, "KP_PGDN")
        map(ki.NUMPAD4, "KP_LEFTARROW")
        map(ki.NUMPAD5, "KP_5")
        map(ki.NUMPAD6, "KP_RIGHTARROW")
        map(ki.NUMPAD7, "KP_HOME")
        map(ki.NUMPAD8, "KP_UPARROW")
        map(ki.NUMPAD9, "KP_PGUP")
        map(ki.DECIMAL, "KP_DEL")
        map(ki.DIVIDE, "KP_SLASH")
        map(ki.SUBTRACT, "KP_MINUS")
        map(ki.ADD, "KP_PLUS")
        map(ki.MULTIPLY, "KP_MULTIPLY")
    end
end

local function lookup_binding(command)
    if not input or not command then
        return nil
    end

    local ok, value = pcall(input.lookupBinding, command)
    if ok and value and value ~= "" and value ~= "(null)" and value ~= "<UNKNOWN KEYNUM>" then
        return value
    end

    return nil
end

local function binding_text(command)
    return lookup_binding(command) or "Unbound"
end

local function build_rml_lists()
    local categories = parse_categories()
    local out = {}

    if #categories == 0 then
        -- The engine looks for kb_act.lst through its search paths, Lua's
        -- io.open only sees the working directory. Keep the tab usable even
        -- when the file cannot be found.
        return '<div class="bind-section"><p class="bind-label">Could not load gfx/shell/kb_act.lst.</p></div>'
    end

    for _, cat in ipairs(categories) do
        table.insert(out, '<div class="bind-section">')
        table.insert(
            out,
            string.format(
                '<h3 class="bind-category">%s</h3>',
                escape_rml(Localize(cat.title))
            )
        )
        table.insert(out, '<ul class="bind-list">')

        for _, item in ipairs(cat.items) do
            table.insert(
                out,
                string.format(
                    '  <li class="bind-item" data-command="%s" onclick="begin_rebind(element)"><span class="bind-label">%s</span><span class="bind-key">%s</span></li>',
                    escape_rml(item.key),
                    escape_rml(Localize(item.label)),
                    escape_rml(binding_text(item.key))
                )
            )
        end

        table.insert(out, "</ul>")
        table.insert(out, "</div>")
    end

    return table.concat(out, "\n")
end

local pending_command = nil
local pending_element = nil

local function hide_modal(document)
    pending_command = nil
    pending_element = nil

    if not document then
        return
    end

    local modal = document:GetElementById("keybind_modal")
    if not modal then
        return
    end

    modal:SetClass("is-visible", false)

    -- Move focus back to the document. Leaving it on a now-hidden child would
    -- keep dispatching key events to that child.
    document:Focus()
end

local function set_item_key(element, key_name)
    if not element then
        return
    end

    local spans = element:GetElementsByTagName("span")
    local key_span = spans[2]
    if key_span then
        key_span.inner_rml = escape_rml(key_name)
    end
end

-- The engine executes "bind" on the next frame, so a full repopulate would
-- still show the old state. Clear the new key from other rows optimistically.
local function clear_key_elsewhere(document, key_name)
    local lst = document and document:GetElementById("bindLst")
    if not lst then
        return
    end

    local escaped = escape_rml(key_name)
    local items = lst:GetElementsByTagName("li")
    for i = 1, #items do
        local spans = items[i]:GetElementsByTagName("span")
        local key_span = spans[2]
        if key_span and key_span.inner_rml == escaped then
            key_span.inner_rml = "Unbound"
        end
    end
end

function begin_rebind(element)
    if not element then
        return
    end

    local command = element:GetAttribute("data-command")
    if not command or command == "" then
        return
    end

    local document = element.owner_document
    local modal = document and document:GetElementById("keybind_modal")
    local label_element = document and document:GetElementById("keybind_modal_label")
    if not modal or not label_element then
        return
    end

    pending_command = command
    pending_element = element

    local spans = element:GetElementsByTagName("span")
    local label = command
    if spans[1] and spans[1].inner_rml then
        label = spans[1].inner_rml
    end

    label_element.inner_rml = label
    modal:SetClass("is-visible", true)
    modal:Focus()
end

function cancel_rebind(document)
    hide_modal(document)
end

local function apply_bind(document, key_name)
    local command = pending_command
    local element = pending_element

    if cmd and command then
        local old_key = lookup_binding(command)
        if old_key then
            pcall(cmd.client, string.format('unbind "%s"\n', old_key))
        end
        pcall(cmd.client, string.format('bind "%s" "%s"\n', key_name, command))
    end

    hide_modal(document)

    if document then
        clear_key_elsewhere(document, key_name)
        set_item_key(element, key_name)
    end
end

function clear_rebind(document)
    local command = pending_command
    local element = pending_element

    if cmd and command then
        local old_key = lookup_binding(command)
        if old_key then
            pcall(cmd.client, string.format('unbind "%s"\n', old_key))
        end
    end

    hide_modal(document)
    set_item_key(element, "Unbound")
end

function on_keybind_keydown(event, document)
    if not pending_command then
        return
    end

    -- The modal owns the keyboard while it is open. Stopping propagation also
    -- prevents RmlUi's default key handling (tab focus, button activation, ...).
    event:StopPropagation()
    event:StopImmediatePropagation()

    local key_id = event.parameters.key_identifier
    if rmlui and rmlui.key_identifier and key_id == rmlui.key_identifier.ESCAPE then
        hide_modal(document)
        return
    end

    local key_name = key_names[key_id]
    if not key_name then
        -- Unsupported key: keep waiting.
        return
    end

    apply_bind(document, key_name)
end

local mouse_button_names = {
    [0] = "MOUSE1",
    [1] = "MOUSE2",
    [2] = "MOUSE3",
    [3] = "MOUSE4",
    [4] = "MOUSE5",
}

function on_keybind_mousedown(event, document)
    if not pending_command then
        return
    end

    event:StopPropagation()
    event:StopImmediatePropagation()

    local btn = event.parameters and event.parameters.button
    local key_name = mouse_button_names[btn]
    if key_name then
        apply_bind(document, key_name)
    end
end

function on_keybind_mousescroll(event, document)
    if not pending_command then
        return
    end

    event:StopPropagation()
    event:StopImmediatePropagation()

    local dy = event.parameters and event.parameters.wheel_delta_y
    if dy and dy < 0 then
        apply_bind(document, "MWHEELUP")
    elseif dy and dy > 0 then
        apply_bind(document, "MWHEELDOWN")
    end
end

function restore_default_binds(document)
    local text = read_game_file("gfx/shell/kb_def.lst")
    if not text then
        return
    end

    local defaults = {}
    local by_command = {}
    for line in text:gmatch("[^\r\n]+") do
        local trimmed = line:match("^%s*(.-)%s*$")
        if trimmed ~= "" and not trimmed:match("^//") then
            local key, command = parse_line(trimmed)
            if key and command then
                table.insert(defaults, { key = key, command = command })
                if not by_command[command] then
                    by_command[command] = key
                end
            end
        end
    end

    if #defaults == 0 then
        return
    end

    if cmd then
        pcall(cmd.client, "unbindall\n")
        for _, entry in ipairs(defaults) do
            pcall(cmd.client, string.format('bind "%s" "%s"\n', entry.key, entry.command))
        end
        pcall(cmd.client, "exec userconfig.cfg\n")
    end

    if not document then
        return
    end

    local lst = document:GetElementById("bindLst")
    if not lst then
        return
    end

    local items = lst:GetElementsByTagName("li")
    for i = 1, #items do
        local item = items[i]
        local command = item:GetAttribute("data-command")
        set_item_key(item, (command and by_command[command]) or "Unbound")
    end
end

function populate_binds(document)
    if not document then
        return
    end

    -- Reloading the document invalidates any element references kept by an
    -- open rebind prompt, so drop the pending state and close the prompt.
    pending_command = nil
    pending_element = nil

    local modal = document:GetElementById("keybind_modal")
    if modal then
        modal:SetClass("is-visible", false)
    end

    local lst = document:GetElementById("bindLst")
    if not lst then
        return
    end

    lst.inner_rml = build_rml_lists()
end
