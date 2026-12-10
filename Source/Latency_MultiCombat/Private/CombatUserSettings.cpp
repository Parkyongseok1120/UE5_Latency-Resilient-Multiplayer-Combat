#include "CombatUserSettings.h"

UCombatUserSettings& UCombatUserSettings::Get()
{
	return *GetMutableDefault<UCombatUserSettings>();
}

float UCombatUserSettings::SanitizeMouseSensitivity(float InSensitivity)
{
	if (!FMath::IsFinite(InSensitivity))
	{
		return DefaultMouseSensitivity;
	}
	const float Rounded = FMath::RoundToFloat(InSensitivity * 100.f) / 100.f;
	return FMath::Clamp(Rounded, MinMouseSensitivity, MaxMouseSensitivity);
}

float UCombatUserSettings::GetMouseSensitivity() const
{
	return SanitizeMouseSensitivity(MouseSensitivity);
}

void UCombatUserSettings::SetMouseSensitivity(float InSensitivity)
{
	MouseSensitivity = SanitizeMouseSensitivity(InSensitivity);
}

void UCombatUserSettings::SaveSettings()
{
	SaveConfig();
}
