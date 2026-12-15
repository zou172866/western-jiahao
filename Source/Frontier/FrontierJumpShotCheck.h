#pragma once
// Standalone Development game only: -unattended -JiahaoShotCheck.
// Drive the actual controller bindings, without sending any desktop input.
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "Components/PoseableMeshComponent.h"

namespace FrontierShotCheck
{
	inline void Start(AFrontierPlayerController* PC)
	{
		auto Press = [PC](const FKey& Key)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
		};
		auto Check = [](bool bPassed, const TCHAR* What)
		{
			if (!bPassed)
			{
				UE_LOG(LogFrontier, Error, TEXT("ShotCheck FAILED: %s"), What);
				FPlatformMisc::RequestExitWithStatus(false, 2);
			}
		};
		auto Snap = [PC](const TCHAR* Name)
		{
			const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ShotCheck"));
			IFileManager::Get().MakeDirectory(*Path, true);
			PC->CaptureViewportScreenshot(Path / (FString(Name) + TEXT(".png")), true);
		};
		FTimerHandle Handle;
		FTimerDelegate Step = FTimerDelegate::CreateWeakLambda(PC,
			[=, Stage=0, StartTime=0.f, Location=FVector::ZeroVector, Rotation=FRotator::ZeroRotator]() mutable
		{
			const float Now = PC->GetWorld()->GetTimeSeconds();
			const float Time = PC->GetJumpShotProgress() * 6.f;
			if (Stage == 0)
			{
				Check(PC->GetPlayMode() == EFrontierPlayMode::MainMenu, TEXT("start menu"));
				Snap(TEXT("Menu"));
				StartTime = Now;
				++Stage;
			}
			else if (Stage == 1 && Now-StartTime > .35f)
			{
				Press(EKeys::Four);
				StartTime = Now;
				++Stage;
			}
			else if (Stage >= 2 && Stage < 7)
			{
				const float Beat[] = {.18f, .69f, 2.13f, 3.26f, 4.12f};
				const TCHAR* Label[] = {TEXT("Sip"),TEXT("Turn"),TEXT("Gather"),TEXT("Release"),TEXT("Hold")};
				if (Time >= Beat[Stage-2])
				{
					Check(PC->GetPlayMode() == EFrontierPlayMode::Roam && PC->GetViewTarget() != PC->GetPawn(), TEXT("third-person camera"));
					if (Stage == 2)
					{
						Location = PC->GetPawn()->GetActorLocation();
						Rotation = PC->GetControlRotation();
					}
					const auto* Body = PC->GetViewTarget()->FindComponentByClass<UPoseableMeshComponent>();
					Check(Body && Body->GetNumBones() >= 16, TEXT("skeleton"));
					UE_LOG(LogFrontier, Log, TEXT("ShotCheck %s at %.3f s"), Label[Stage-2], Time);
					Snap(Label[Stage-2]);
					++Stage;
				}
				else if (Now-StartTime>7.f) Check(false,TEXT("playback timeout"));
			}
			else if (Stage==7 && Now-StartTime>6.3f)
			{
				Check(!PC->IsJumpShotActive() && PC->GetViewTarget()==PC->GetPawn(), TEXT("return"));
				Check(PC->GetPawn()->GetActorLocation().Equals(Location, 1.f) && Rotation.Equals(PC->GetControlRotation(), .01f), TEXT("pose restored"));
				Snap(TEXT("Return"));
				Press(EKeys::Four);
				StartTime = Now;
				++Stage;
			}
			else if (Stage==8 && Now-StartTime>.45f)
			{
				Check(PC->IsJumpShotActive(),TEXT("replay from roam"));
				Press(EKeys::Four);
				StartTime = Now;
				++Stage;
			}
			else if (Stage==9 && Now-StartTime>.12f)
			{
				Check(Time>0 && Time<.4f,TEXT("restart"));
				Press(EKeys::Escape);
				StartTime = Now;
				++Stage;
			}
			else if (Stage==10 && Now-StartTime>.15f)
			{
				Check(!PC->IsJumpShotActive() && PC->GetPlayMode()==EFrontierPlayMode::Roam,TEXT("cancel"));
				PC->EnterPlazaChallenge();
				Press(EKeys::Four);
				StartTime = Now;
				++Stage;
			}
			else if (Stage==11 && Now-StartTime>.36f)
			{
				Check(PC->IsJumpShotActive() && PC->GetChallengeElapsedSec()>.2f,TEXT("challenge continues"));
				Snap(TEXT("Challenge"));
				StartTime = Now;
				++Stage;
			}
			else if (Stage==12 && Now-StartTime>.15f)
			{
				PC->PausePlaza();
				Check(!PC->IsJumpShotActive(),TEXT("pause cancels"));
				PC->ResumePlaza();
				PC->OpenPortraitStudio();
				Press(EKeys::Four);
				StartTime = Now;
				++Stage;
			}
			else if (Stage==13 && Now-StartTime>.42f)
			{
				Check(!PC->IsJumpShotActive() && PC->GetPlayMode()==EFrontierPlayMode::PortraitStudio,TEXT("gallery remains separate"));
				UE_LOG(LogFrontier, Log, TEXT("ShotCheck PASS playback, return, replay, cancel, challenge, portrait"));
				++Stage;
				FPlatformMisc::RequestExit(false);
			}
		});
		PC->GetWorldTimerManager().SetTimer(Handle,Step,.024f,true,1.2f);
	}
}
