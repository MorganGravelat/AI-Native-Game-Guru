// Fill out your copyright notice in the Description page of Project Settings.

#include "DashLogic.h"

namespace
{
	int32 MaxChargesOf(const FDashSettings& Settings)
	{
		return FMath::Max(1, Settings.MaxCharges);
	}
}

int32 FDashState::GetCharges(const FDashSettings& Settings) const
{
	const int32 Max = MaxChargesOf(Settings);
	return Charges < 0 ? Max : FMath::Min(Charges, Max);
}

bool FDashState::CanStart(const FDashSettings& Settings, bool bAirborne) const
{
	if (Phase == EDashPhase::Dashing || GetCharges(Settings) <= 0)
	{
		return false;
	}

	if (bAirborne && Settings.MaxAirDashes >= 0 && AirDashesUsed >= Settings.MaxAirDashes)
	{
		return false;
	}

	return Settings.Distance > 0.0f && Settings.DurationSeconds > 0.0f;
}

bool FDashState::TryStart(const FDashSettings& Settings, bool bAirborne, float DurationLimit)
{
	if (!CanStart(Settings, bAirborne))
	{
		return false;
	}

	const float Duration = DurationLimit >= 0.0f ? FMath::Min(Settings.DurationSeconds, DurationLimit) : Settings.DurationSeconds;
	if (Duration <= 0.0f)
	{
		return false;
	}

	Charges = GetCharges(Settings) - 1;
	Phase = EDashPhase::Dashing;
	DashElapsed = 0.0f;
	ActiveDashDuration = Duration;
	InvulnerabilityRemaining = Settings.bInvulnerable ? FMath::Max(0.0f, Settings.InvulnerabilitySeconds) : 0.0f;

	if (bAirborne)
	{
		++AirDashesUsed;
	}

	return true;
}

EDashEvent FDashState::Advance(const FDashSettings& Settings, float DeltaSeconds)
{
	const float Delta = FMath::Max(0.0f, DeltaSeconds);
	InvulnerabilityRemaining = FMath::Max(0.0f, InvulnerabilityRemaining - Delta);

	if (Phase == EDashPhase::Dashing)
	{
		DashElapsed += Delta;
		if (DashElapsed < ActiveDashDuration)
		{
			return EDashEvent::None;
		}

		Phase = GetCharges(Settings) > 0 ? EDashPhase::Ready : EDashPhase::Cooldown;
		DashElapsed = 0.0f;
		ActiveDashDuration = 0.0f;
		return EDashEvent::DashEnded;
	}

	const int32 Max = MaxChargesOf(Settings);
	const int32 Current = GetCharges(Settings);
	if (Current >= Max)
	{
		// Also repairs a state left over from a larger MaxCharges.
		Charges = Max;
		Phase = EDashPhase::Ready;
		RechargeElapsed = 0.0f;
		return EDashEvent::None;
	}

	RechargeElapsed += Delta;
	if (RechargeElapsed < Settings.CooldownSeconds)
	{
		return EDashEvent::None;
	}

	Charges = Current + 1;
	RechargeElapsed = 0.0f;
	Phase = EDashPhase::Ready;
	return EDashEvent::ChargeRestored;
}

bool FDashState::Interrupt(const FDashSettings& Settings)
{
	if (Phase != EDashPhase::Dashing)
	{
		return false;
	}

	Phase = GetCharges(Settings) > 0 ? EDashPhase::Ready : EDashPhase::Cooldown;
	DashElapsed = 0.0f;
	ActiveDashDuration = 0.0f;
	InvulnerabilityRemaining = 0.0f;
	return true;
}

void FDashState::Reset()
{
	*this = FDashState();
}

float FDashState::GetCooldownRemaining(const FDashSettings& Settings) const
{
	if (GetCharges(Settings) >= MaxChargesOf(Settings))
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, Settings.CooldownSeconds - RechargeElapsed);
}

float FDashState::GetReadyFraction(const FDashSettings& Settings) const
{
	if (GetCharges(Settings) > 0)
	{
		return 1.0f;
	}

	return Settings.CooldownSeconds > 0.0f ? FMath::Clamp(RechargeElapsed / Settings.CooldownSeconds, 0.0f, 1.0f) : 1.0f;
}

float FDashMath::ComputeSpeed(float Distance, float DurationSeconds)
{
	return (Distance > 0.0f && DurationSeconds > 0.0f) ? Distance / DurationSeconds : 0.0f;
}

FVector FDashMath::ResolveDirection(const FVector& MovementInput, const FVector& Facing)
{
	const FVector FlatInput(MovementInput.X, MovementInput.Y, 0.0);
	if (!FlatInput.IsNearlyZero(0.01))
	{
		return FlatInput.GetSafeNormal();
	}

	return FVector(Facing.X, Facing.Y, 0.0).GetSafeNormal();
}

float FDashMath::ClampCooldown(float CooldownSeconds, float MinimumSeconds)
{
	return FMath::Max(FMath::Max(0.0f, MinimumSeconds), CooldownSeconds);
}
