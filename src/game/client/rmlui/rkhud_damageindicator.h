#ifndef RKHUD_DAMAGEINDICATOR_H
#define RKHUD_DAMAGEINDICATOR_H

#include <deque>

#include "rmlui/rkhud_elem_interface.h"
#include "rocket_interface.h"
#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>
#pragma pop_macro("Assert")
#include "mathlib/vector.h"
#include "utlvector.h"

class RkHudDamageIndicator : public CRocketHudElem
{
public:
	struct DamageEntry
	{
		float left_px = 0.0f;
		float top_px = 0.0f;
		float width_px = 0.0f;
		float height_px = 0.0f;
		float rotation_deg = 0.0f;
		float alpha = 1.0f;
		Rml::String style;
	};

	static struct DiData
	{
		bool has_damage = false;
		std::deque<DamageEntry> entries;
	} diData;

	explicit RkHudDamageIndicator(const char *value);
	virtual ~RkHudDamageIndicator();
	static RkHudDamageIndicator m_Instance;

	// Overrides from CRocketHudElem
	void LevelInit(void) override;
	void LevelShutdown(void) override;
	void SetActive(bool bActive) override;
	bool ShouldDraw(void) override;
	void ShowPanel(bool bShow, bool force) override;
	void Update(void) override;

	// Called from the Damage user message (CHudHealth::MsgFunc_Damage).
	void OnDamage(int damageTaken, const Vector &vecFrom);

	Rml::ElementDocument *m_pInstance = nullptr;
	bool m_bVisible = false;
	Rml::DataModelHandle m_dataModel = nullptr;

private:
	struct damage_t
	{
		int iScale;
		float flLifeTime;
		float flStartTime;
		Vector vecDelta; // Damage origin relative to the player
	};

	void GetDamagePosition(const Vector &vecDelta, float flRadius, float &xpos, float &ypos, float &flRotation) const;

	CUtlVector<damage_t> m_vecDamages;
};

void UnloadRkDamageIndicator();
void LoadRkDamageIndicator();

#endif // RKHUD_DAMAGEINDICATOR_H
