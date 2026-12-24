// Fill out your copyright notice in the Description page of Project Settings.

#include "CampaignProgress.h"

void FCampaignProgress::ClearTotals()
{
	LevelsCleared = 0;
	CarriedSurvivalSeconds = 0.0f;
	bCurrentLevelCleared = false;
}

void FCampaignProgress::StartCampaign()
{
	bSingleLevel = false;
	SingleLevelId = NAME_None;
	CurrentIndex = 0;
	ClearTotals();
}

bool FCampaignProgress::StartSingleLevel(FName Id)
{
	if (Id.IsNone())
	{
		return false;
	}

	bSingleLevel = true;
	SingleLevelId = Id;
	CurrentIndex = 0;
	ClearTotals();
	return true;
}

bool FCampaignProgress::StartCampaignAt(FName Id)
{
	const int32 Index = LevelOrder.IndexOfByKey(Id);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	StartCampaign();
	CurrentIndex = Index;
	return true;
}

void FCampaignProgress::Reset()
{
	if (bSingleLevel)
	{
		ClearTotals();
		return;
	}

	StartCampaign();
}

bool FCampaignProgress::IsFinalLevel() const
{
	return bSingleLevel || CurrentIndex >= LevelOrder.Num() - 1;
}

FName FCampaignProgress::GetCurrentLevelId() const
{
	if (bSingleLevel)
	{
		return SingleLevelId;
	}

	return LevelOrder.IsValidIndex(CurrentIndex) ? LevelOrder[CurrentIndex] : NAME_None;
}

FName FCampaignProgress::GetNextLevelId() const
{
	return (!bSingleLevel && LevelOrder.IsValidIndex(CurrentIndex + 1)) ? LevelOrder[CurrentIndex + 1] : NAME_None;
}

void FCampaignProgress::RecordLevelCleared(float LevelSurvivalSeconds)
{
	if (bCurrentLevelCleared)
	{
		return;
	}

	bCurrentLevelCleared = true;
	++LevelsCleared;
	CarriedSurvivalSeconds += FMath::Max(0.0f, LevelSurvivalSeconds);
}

bool FCampaignProgress::Advance(float LevelSurvivalSeconds)
{
	if (IsFinalLevel())
	{
		return false;
	}

	RecordLevelCleared(LevelSurvivalSeconds);
	++CurrentIndex;
	bCurrentLevelCleared = false;
	return true;
}
