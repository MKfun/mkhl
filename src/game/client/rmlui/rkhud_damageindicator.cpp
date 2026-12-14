#include "rkhud_damageindicator.h"

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core.h>
#pragma pop_macro("Assert")

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "cl_util.h"
#include "hud.h"

RkHudDamageIndicator RkHudDamageIndicator::m_Instance = RkHudDamageIndicator("hud_damageindicator");
RkHudDamageIndicator::DiData RkHudDamageIndicator::diData;

namespace
{
// Mirrors the old VGUI damage indicator scheme values.
constexpr float kMaxDamage = 100.0f;
constexpr float kMinWidth = 10.0f;
constexpr float kMaxWidth = 100.0f;
constexpr float kMinHeight = 20.0f;
constexpr float kMaxHeight = 100.0f;
constexpr float kStartRadius = 140.0f;
constexpr float kEndRadius = 120.0f;
constexpr float kMinTime = 1.0f;
constexpr float kMaxTime = 2.0f;
constexpr float kTravelTime = 0.1f;
constexpr float kFadeOutPercentage = 0.7f;
constexpr float kNoise = 0.1f;
constexpr float kPi = 3.14159265358979323846f;

documentReloadFuncs damageIndicatorDocReloadFuncs;

float Remap(float value, float inMin, float inMax, float outMin, float outMax)
{
	if (inMax == inMin)
		return outMin;

	return outMin + (value - inMin) * (outMax - outMin) / (inMax - inMin);
}
} // namespace

void UnloadRkDamageIndicator()
{
	RkHudDamageIndicator &indicator = RkHudDamageIndicator::m_Instance;
	if (!indicator.m_pInstance)
		return; // Not loaded, nothing to unload

	Rml::Context *hudCtx = RocketUI()->AccessHudContext();
	if (hudCtx)
	{
		hudCtx->RemoveDataModel("damageindicator_model");
		indicator.m_dataModel = nullptr;
	}
	else
	{
		Warning("Couldn't access hudCtx to unload damageindicator datamodel\n");
	}

	indicator.m_pInstance->Close();
	indicator.m_pInstance = nullptr;
	indicator.m_bVisible = false;
	RkHudDamageIndicator::diData.entries.clear();
	RkHudDamageIndicator::diData.has_damage = false;
}

void LoadRkDamageIndicator()
{
	damageIndicatorDocReloadFuncs.LoadDocument = &LoadRkDamageIndicator;
	damageIndicatorDocReloadFuncs.UnloadDocument = &UnloadRkDamageIndicator;

	RkHudDamageIndicator &indicator = RkHudDamageIndicator::m_Instance;

	Rml::Context *hudCtx = RocketUI()->AccessHudContext();
	if (!hudCtx)
	{
		Error("Couldn't access hudctx!\n");
		return;
	}

	if (indicator.m_pInstance || indicator.m_dataModel)
	{
		Warning("RkHudDamageIndicator already loaded, call unload first!\n");
		return;
	}

	Rml::DataModelConstructor constructor = hudCtx->CreateDataModel("damageindicator_model");
	if (!constructor)
	{
		Error("Couldn't create datamodel for damageindicator!\n");
		return;
	}

	static bool isStructRegistered = false;
	if (!isStructRegistered)
	{
		if (auto entryHandle = constructor.RegisterStruct<RkHudDamageIndicator::DamageEntry>())
		{
			entryHandle.RegisterMember("left_px", &RkHudDamageIndicator::DamageEntry::left_px);
			entryHandle.RegisterMember("top_px", &RkHudDamageIndicator::DamageEntry::top_px);
			entryHandle.RegisterMember("width_px", &RkHudDamageIndicator::DamageEntry::width_px);
			entryHandle.RegisterMember("height_px", &RkHudDamageIndicator::DamageEntry::height_px);
			entryHandle.RegisterMember("rotation_deg", &RkHudDamageIndicator::DamageEntry::rotation_deg);
			entryHandle.RegisterMember("alpha", &RkHudDamageIndicator::DamageEntry::alpha);
			entryHandle.RegisterMember("style", &RkHudDamageIndicator::DamageEntry::style);
			isStructRegistered = true;
		}
	}

	static bool isArrayRegistered = false;
	if (!isArrayRegistered)
	{
		constructor.RegisterArray<std::deque<RkHudDamageIndicator::DamageEntry>>();
		isArrayRegistered = true;
	}

	constructor.Bind("has_damage", &RkHudDamageIndicator::diData.has_damage);
	constructor.Bind("damage_entries", &RkHudDamageIndicator::diData.entries);

	indicator.m_dataModel = constructor.GetModelHandle();

	indicator.m_pInstance = RocketUI()->LoadDocumentFileIntoHud("body", "GAME", "rocketui/hud_damageindicator.rml", &damageIndicatorDocReloadFuncs);
	if (!indicator.m_pInstance)
	{
		Error("Couldn't create hud_damageindicator document!\n");
		return;
	}

	indicator.SetActive(true);
	indicator.m_pInstance->Show();
	indicator.m_pInstance->PullToFront();
}

RkHudDamageIndicator::RkHudDamageIndicator(const char *value)
    : m_bVisible(false)
{
}

RkHudDamageIndicator::~RkHudDamageIndicator() noexcept
{
}

void RkHudDamageIndicator::LevelInit()
{
	if (!RocketUI() || !RocketUI()->IsInitialized())
		return;

	m_vecDamages.Purge();
	LoadRkDamageIndicator();
}

void RkHudDamageIndicator::LevelShutdown()
{
	m_vecDamages.Purge();
	diData.entries.clear();
	diData.has_damage = false;

	UnloadRkDamageIndicator();
}

void RkHudDamageIndicator::ShowPanel(bool bShow, bool force)
{
	if (!m_pInstance)
		return;

	if (bShow)
	{
		if (!m_bVisible)
			m_pInstance->Show();
	}
	else if (m_bVisible)
	{
		m_pInstance->Hide();
	}

	m_bVisible = bShow;
}

void RkHudDamageIndicator::SetActive(bool bActive)
{
	ShowPanel(bActive, false);
}

bool RkHudDamageIndicator::ShouldDraw()
{
	return m_bVisible && !m_vecDamages.IsEmpty();
}

void RkHudDamageIndicator::OnDamage(int damageTaken, const Vector &vecFrom)
{
	if (damageTaken <= 0)
		return;

	damage_t damage;
	damage.iScale = std::min(damageTaken, static_cast<int>(kMaxDamage));
	damage.flStartTime = gHUD.m_flTime;
	damage.flLifeTime = damage.flStartTime +
		Remap(static_cast<float>(damage.iScale), 0.0f, kMaxDamage, kMinTime, kMaxTime);

	Vector vecOrigin = vecFrom;
	if (vecOrigin == vec3_origin)
		vecOrigin = gHUD.m_vecOrigin;

	damage.vecDelta = vecOrigin - gHUD.m_vecOrigin;
	VectorNormalize(damage.vecDelta);

	damage.vecDelta[0] += gEngfuncs.pfnRandomFloat(-kNoise, kNoise);
	damage.vecDelta[1] += gEngfuncs.pfnRandomFloat(-kNoise, kNoise);
	damage.vecDelta[2] += gEngfuncs.pfnRandomFloat(-kNoise, kNoise);
	VectorNormalize(damage.vecDelta);

	m_vecDamages.AddToTail(damage);
}

void RkHudDamageIndicator::GetDamagePosition(const Vector &vecDelta, float flRadius, float &xpos, float &ypos, float &flRotation) const
{
	Vector playerAngles;
	memcpy(&playerAngles, &gHUD.m_vecAngles, sizeof(Vector));

	Vector forward;
	AngleVectors(playerAngles, forward, nullptr, nullptr);
	forward.z = 0.0f;

	if (VectorNormalize(forward) == 0.0f)
	{
		forward.x = cosf(playerAngles.y * kPi / 180.0f);
		forward.y = sinf(playerAngles.y * kPi / 180.0f);
	}

	const Vector up(0.0f, 0.0f, 1.0f);
	Vector right;
	CrossProduct(up, forward, right);

	const float front = DotProduct(vecDelta, forward);
	const float side = DotProduct(vecDelta, right);

	const float localX = flRadius * -side;
	const float localY = flRadius * -front;

	// TF2: rotation is derived from the local offset, then the quad is rotated by -flRotation.
	flRotation = atan2f(localX, localY) * 180.0f / kPi + 180.0f;

	xpos = ScreenWidth * 0.5f + localX;
	ypos = ScreenHeight * 0.5f + localY;
}

// Called from CHud::Think every frame.
void RkHudDamageIndicator::Update()
{
	if (!m_pInstance || !m_dataModel || !m_bVisible)
		return;

	const float now = gHUD.m_flTime;
	const float scale = std::max(ScreenHeight, 1) / 480.0f;

	for (int i = m_vecDamages.Count() - 1; i >= 0; --i)
	{
		if (now >= m_vecDamages[i].flLifeTime)
			m_vecDamages.Remove(i);
	}

	const int count = m_vecDamages.Count();
	const bool hadEntries = !diData.entries.empty();
	diData.entries.resize(count);

	for (int i = 0; i < count; ++i)
	{
		const damage_t &damage = m_vecDamages[i];
		const float clampedDamage = std::clamp(static_cast<float>(damage.iScale), 0.0f, kMaxDamage);

		const float width = Remap(clampedDamage, 0.0f, kMaxDamage, kMinWidth, kMaxWidth) * 0.5f * scale;
		const float height = Remap(clampedDamage, 0.0f, kMaxDamage, kMinHeight, kMaxHeight) * 0.5f * scale;

		const float timeSinceStart = now - damage.flStartTime;
		const float radius = Remap(std::min(timeSinceStart, kTravelTime), 0.0f, kTravelTime, kStartRadius, kEndRadius) * scale;

		float xpos = 0.0f;
		float ypos = 0.0f;
		float rotation = 0.0f;
		GetDamagePosition(damage.vecDelta, radius, xpos, ypos, rotation);

		const float duration = std::max(damage.flLifeTime - damage.flStartTime, 0.001f);
		const float percent = std::clamp(timeSinceStart / duration, 0.0f, 1.0f);
		const float alpha = percent <= kFadeOutPercentage
			? 1.0f
			: 1.0f - Remap(percent, kFadeOutPercentage, 1.0f, 0.0f, 1.0f);

		DamageEntry &entry = diData.entries[i];
		entry.left_px = xpos - width;
		entry.top_px = ypos - height;
		entry.width_px = width * 2.0f;
		entry.height_px = height * 2.0f;
		entry.rotation_deg = rotation;
		entry.alpha = alpha;

		char style[256];
		snprintf(style, sizeof(style),
			"left: %.1fpx; top: %.1fpx; width: %.1fpx; height: %.1fpx; opacity: %.3f; transform: rotate(%.1fdeg);",
			entry.left_px, entry.top_px, entry.width_px, entry.height_px, entry.alpha, -entry.rotation_deg);
		entry.style = style;
	}

	diData.has_damage = count > 0;

	if (count > 0 || hadEntries)
	{
		m_dataModel.DirtyVariable("damage_entries");
		m_dataModel.DirtyVariable("has_damage");
	}
}
