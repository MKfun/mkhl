local cvar = require("hltypes.engine.cvar")

local function update_checkbox(element)
local convar = element:GetAttribute("cvar")
local val = cvar.getBool(convar)

local input = element.first_child
if not input then
	local doc = element.owner_document
	local maxrange = element:GetAttribute("max")
	local minrange = element:GetAttribute("min")
	local step = element:GetAttribute("step")

	input = doc:CreateElement("input")
	input = element:AppendChild(input)
	input:SetAttribute("type", "checkbox")
	input:SetAttribute("id", "cb3-8")
	input:SetClass("tgl", true)
	input:SetClass("tgl-skewed", true)
	end

	input:SetAttribute("checked", tostring(val))
end

local function update_textinput(element)
end

local function update_slider(element)
	local convar = element:GetAttribute("cvar")
	local val = cvar.getFloat(convar)

	local input = element.first_child
	if not input then
		local doc = element.owner_document
		local maxrange = element:GetAttribute("max")
		local minrange = element:GetAttribute("min")
		local step = element:GetAttribute("step")

		input = doc:CreateElement("input")
		input = element:AppendChild(input)
		input:SetAttribute("type", "range")
		input:SetAttribute("max", tostring(maxrange))
		input:SetAttribute("min", tostring(minrange))
		input:SetAttribute("step", tostring(step))
		end

		input:SetAttribute("value", tostring(val))
end
local function update_combobox(element)
	if not element then return false end
	local convar = element:GetAttribute("cvar")
	local val = cvar.getString(convar)
	local count = element:GetNumOptions()
	for i = 0, count - 1 do
		local option_el = element:GetOption(i)
		if option_el and option_el.inner_rml == val then
			element:SetSelection(i)
		end
	end
end

local function update_playermodel(element)
	local val = cvar.getString("model")
	local finmodel = ("models/player/%s/%s.mdl"):format(val, val)
	element:SetAttribute("src", tostring(finmodel))
end

local actions = {
	["cvar-checkbox"] = update_checkbox,
	["cvar-string"] = update_textinput,
	["cvar-slider"] = update_slider,
	["select"] = update_combobox,
	["modelview"] = update_playermodel,
	default = function(el) end

}
local names =
{
	"cvar-checkbox",
	"cvar-string",
	"cvar-slider",
	"cvar-combobox",
	"modelview"
}
function update_all_cvars(document)
	for _, tname in ipairs(names) do
		for _, child_el in ipairs(document:GetElementsByTagName(tname)) do
			local handler = actions[child_el.tag_name] or actions.default
			handler(child_el)
		end
	end
end


rmlui.RegisterTag("cvar-checkbox")
rmlui.RegisterTag("cvar-slider")
rmlui.RegisterTag("cvar-string")
rmlui.RegisterTag("cvar-combobox")
