// R 각성 도입 연출
#include "CombatFX/TGInkAwakeningFX.h"
#include "Public/TGPlayerCharacter.h"
#include "Enemy/EnemyCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "UI/TGHUDWidget.h"
#include "UI/TGNoticeWidget.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraSimCache.h"
#include "ShaderCompiler.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/VolumeTexture.h"
#include "Engine/TextureRenderTargetVolume.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "TextureResource.h"
#include "RHICommandList.h"
#include "RHIGPUReadback.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "TextureCompiler.h"
#include "InkVolumeBoundsV20.inl"

// 확정한 연출에 쓰는 실행 옵션(-Q…)을 고정한 목록. 여기 없는 옵션은 꺼진 것과 같음
static bool InkFlag(const TCHAR* Name)
{
	static const TCHAR* const Approved[] = {
		TEXT("QFluidStudy"),
		TEXT("QFluidNoFan"),
		TEXT("QFluidHiRes"),
		TEXT("QFluidVolume"),
		TEXT("QFluidDye"),
		TEXT("QInkDesignB"),
		TEXT("QInkInterface"),
		TEXT("QInkBackgroundCapture"),
	};
	for (const TCHAR* Flag : Approved)
	{
		if (FCString::Stricmp(Flag, Name) == 0)
		{
			return true;
		}
	}
	return false;
}

namespace
{
	// D3D12의 Read3DSurfaceFloatData는 PF_A32B32G32R32F를 받지 않으므로
	// 시뮬 정밀도는 그대로 두고 z 단면마다 스테이징 텍스처로 읽음. QFluidMeasure 옵션의 진단에서만 부름
	bool ReadInkVolumeFloat4(FRHICommandListImmediate& RHICmdList, FRHITexture* Texture, TArray<FLinearColor>& Values)
	{
		const FIntVector Size = Texture->GetSizeXYZ();
		if (Texture->GetFormat() != PF_A32B32G32R32F)
		{
			TArray<FFloat16Color> HalfValues;
			RHICmdList.Read3DSurfaceFloatData(Texture, FIntRect(0, 0, Size.X, Size.Y), FIntPoint(0, Size.Z), HalfValues);
			Values.Reserve(HalfValues.Num());
			for (const auto& V : HalfValues)
			{
				Values.Add(FLinearColor(V.R.GetFloat(), V.G.GetFloat(), V.B.GetFloat(), V.A.GetFloat()));
			}
			return Values.Num() == Size.X * Size.Y * Size.Z;
		}
		static_assert(sizeof(FLinearColor) == sizeof(float) * 4);
		TArray<TUniquePtr<FRHIGPUTextureReadback>> Slices;
		Slices.Reserve(Size.Z);
		RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::Unknown, ERHIAccess::CopySrc));
		for (int32 Z = 0; Z < Size.Z; ++Z)
		{
			auto Readback = MakeUnique<FRHIGPUTextureReadback>(FName(*FString::Printf(TEXT("InkVolumeSlice_%d"), Z)));
			Readback->EnqueueCopy(RHICmdList, Texture, FIntVector(0, 0, Z), 0, FIntVector(Size.X, Size.Y, 1));
			Slices.Add(MoveTemp(Readback));
		}
		RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::CopySrc, ERHIAccess::SRVMask));
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		Values.SetNumUninitialized(Size.X * Size.Y * Size.Z);
		for (int32 Z = 0; Z < Size.Z; ++Z)
		{
			int32 RowPitch = 0, BufferHeight = 0;
			void* Data = Slices[Z]->Lock(RowPitch, &BufferHeight);
			if (!Data || RowPitch < Size.X || BufferHeight < Size.Y)
			{
				if (Data)
				{
					Slices[Z]->Unlock();
				}
				Values.Reset();
				return false;
			}
			for (int32 Y = 0; Y < Size.Y; ++Y)
			{
				const uint8* Row = static_cast<const uint8*>(Data) + int64(Y) * RowPitch * sizeof(FLinearColor);
				FMemory::Memcpy(Values.GetData() + (Z * Size.Y + Y) * Size.X, Row, Size.X * sizeof(FLinearColor));
			}
			Slices[Z]->Unlock();
		}
		return true;
	}

	float InkEase(float A, float B, float T)
	{
		const float U = FMath::Clamp((T - A) / (B - A), 0.f, 1.f);
		return U * U * (3 - 2 * U);
	}
}

UTGInkAwakeningFX::UTGInkAwakeningFX()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UTGInkAwakeningFX::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<ATGPlayerCharacter>(GetOwner());
	if (!Player)
	{
		return;
	}
	AddTickPrerequisiteActor(Player);
	AddTickPrerequisiteComponent(Player->GetMesh());
	// 팀 각성 몽타주(공중 명상) · 소리는 이 플레이어 인스턴스에서만 끄고 이 연출로 대신함
	Player->AwakeningMontage = nullptr;
	Player->AwakeningSound = nullptr;
	Player->OnAwakeningStateChanged.AddDynamic(this, &UTGInkAwakeningFX::OnAwakening);
	Post = NewObject<UPostProcessComponent>(Player, TEXT("R_InkPresentation"));
	Post->bUnbound = true;
	Post->Priority = 200;
	Post->bEnabled = false;
	Post->RegisterComponent();
	const TCHAR* PostPath = InkFlag(TEXT("QInkInterface")) ? TEXT("/Game/QPlay/M_RInkPost_V177.M_RInkPost_V177")
		: InkFlag(TEXT("QInkDesignB"))                     ? TEXT("/Game/QPlay/M_RInkPost_DesignB.M_RInkPost_DesignB")
		: InkFlag(TEXT("QFluidStudy"))                     ? TEXT("/Game/QPlay/M_RInkPost_Fluid.M_RInkPost_Fluid")
														   : TEXT("/Game/QPlay/M_RInkPost_V20.M_RInkPost_V20");
	PostMID = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, PostPath), this);
	Post->AddOrUpdateBlendable(PostMID, 1);
	const bool bFluidTest = InkFlag(TEXT("QFluidStudy"));
	// 유체 시스템은 쓰지 않음: 경로만 고르고 에셋은 불러오지 않은 채 빈 컴포넌트만 등록함
	if (bFluidTest)
	{
		FluidStudy = NewObject<UNiagaraComponent>(Player, TEXT("R_FluidStudy"));
		FluidStudy->SetAutoActivate(false);
		const TCHAR* FluidPath = InkFlag(TEXT("QInkGas")) ? TEXT("/Game/QPlay/FluidStudy/NS_R_DyePrototype.NS_R_DyePrototype")
			: InkFlag(TEXT("QFluidStock")) ? TEXT("/NiagaraFluids/Templates/Liquid/3D/Systems/Grid3D_Flip_Hose.Grid3D_Flip_Hose")
			: InkFlag(TEXT("QFluidDye"))   ? TEXT("/Game/QPlay/FluidStudy/NS_R_PigmentLiquidPrototype.NS_R_PigmentLiquidPrototype")
										   : TEXT("/Game/QPlay/FluidStudy/NS_R_LiquidPrototype.NS_R_LiquidPrototype");
		if (InkFlag(TEXT("QInkDesignB")))
		{
			FluidPath = TEXT("/Game/QPlay/FluidStudy/NS_R_DesignBPrototype.NS_R_DesignBPrototype");
		}
		if (InkFlag(TEXT("QInkInterface")))
		{
			FluidPath = TEXT("/Game/QPlay/FluidStudy/NS_R_InterfaceFlowPrototype.NS_R_InterfaceFlowPrototype");
		}
		(void)FluidPath;
		FluidStudy->RegisterComponent();
	}
	for (int I = 0; I < (bFluidTest ? 0 : 127); ++I)
	{
		const bool bEmpty = I > 117 || InkVolumeBounds[I][3] <= InkVolumeBounds[I][0];
		if (bEmpty && VolumeFrames.Num() > 0)
		{
			UVolumeTexture* EmptyTexture = VolumeFrames[0];
			VolumeFrames.Add(EmptyTexture);
			continue;
		}
		const FString Path = FString::Printf(TEXT("/Game/QPlay/InkV20/T_InkDensity_%03d.T_InkDensity_%03d"), I, I);
		if (auto* Texture = LoadObject<UVolumeTexture>(nullptr, *Path))
		{
			VolumeFrames.Add(Texture);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("InkR V20: loaded %d volume frames"), VolumeFrames.Num());
	if (FluidStudy && InkFlag(TEXT("QFluidDye")))
	{
		// 유체 시뮬을 막아 내용은 쓰이지 않으므로 아주 작은 크기로 자리만 둠
		const int32 N = 4;
		const EPixelFormat DyeFormat = InkFlag(TEXT("QInkInterface")) ? PF_A32B32G32R32F : PF_FloatRGBA;
		auto MakeDyeRT = [&](const TCHAR* Name)
		{
			auto* RT = NewObject<UTextureRenderTargetVolume>(this, Name);
			RT->bCanCreateUAV = true;
			RT->bSupportsUAV = true;
			RT->bForceLinearGamma = true;
			RT->Filter = TF_Trilinear;
			RT->Init(N, N, FMath::RoundToInt(N * 500.f / 600.f), DyeFormat);
			RT->UpdateResourceImmediate(true);
			return RT;
		};
		UE_LOG(LogTemp, Display, TEXT("INK_DYE_STORAGE resolution=%d interface32=%d"), N, DyeFormat == PF_A32B32G32R32F);
		InkDyeA = MakeDyeRT(TEXT("InkDyeA"));
		InkDyeB = MakeDyeRT(TEXT("InkDyeB"));
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkDyeReadRT"), InkDyeA);
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkDyeWriteRT"), InkDyeB);
		FluidStudy->SetForceSolo(true);
		FluidStudy->AddTickPrerequisiteComponent(this);
		const TCHAR* DropletPath = InkFlag(TEXT("QInkInterface")) ? TEXT("/Game/QPlay/FluidStudy/M_RInterfaceDroplets.M_RInterfaceDroplets")
																  : TEXT("/Game/QPlay/FluidStudy/M_RPigmentDroplets.M_RPigmentDroplets");
		if (auto* Mat = LoadObject<UMaterialInterface>(nullptr, DropletPath))
		{
			DropletMID = UMaterialInstanceDynamic::Create(Mat, this);
			FluidStudy->SetVariableMaterial(TEXT("User.InkDropletMaterial"), DropletMID);
		}
	}
	if (FluidStudy && InkFlag(TEXT("QFluidSurface")))
	{
		auto MakeRT = [&](const TCHAR* Name)
		{
			auto* RT = NewObject<UTextureRenderTargetVolume>(this, Name);
			RT->bCanCreateUAV = true;
			RT->bSupportsUAV = true;
			RT->bForceLinearGamma = true;
			RT->Filter = TF_Bilinear;
			RT->Init(32, 32, 32, PF_FloatRGBA);
			RT->UpdateResourceImmediate(true);
			return RT;
		};
		InkDensityRT = MakeRT(TEXT("InkDensityRT"));
		InkColorRT = MakeRT(TEXT("InkColorRT"));
		FluidStudy->SetRenderingEnabled(false);
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkDensityRT"), InkDensityRT);
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkColorRT"), InkColorRT);
		PostMID->SetTextureParameterValue(TEXT("NativeDensity"), InkDensityRT);
		PostMID->SetTextureParameterValue(TEXT("NativeColor"), InkColorRT);
		PostMID->SetScalarParameterValue(TEXT("NativeActive"), 1);
	}
	if (FluidStudy)
	{
		const TCHAR* FluidMaterial = InkFlag(TEXT("QInkGas")) ? TEXT("/Game/QPlay/FluidStudy/M_RDyeVolume.M_RDyeVolume")
			: InkFlag(TEXT("QFluidDye"))                      ? TEXT("/Game/QPlay/FluidStudy/M_RFluidDyeVolume.M_RFluidDyeVolume")
			: InkFlag(TEXT("QFluidVolume"))                   ? TEXT("/Game/QPlay/FluidStudy/M_RFluidVolume.M_RFluidVolume")
															  : TEXT("/Game/QPlay/FluidStudy/M_RFluidPigment.M_RFluidPigment");
		if (InkFlag(TEXT("QInkDesignB")))
		{
			FluidMaterial = TEXT("/Game/QPlay/FluidStudy/M_RDesignBVolume.M_RDesignBVolume");
		}
		if (InkFlag(TEXT("QInkInterface")))
		{
			FluidMaterial = TEXT("/Game/QPlay/FluidStudy/M_RInkCarrierHidden.M_RInkCarrierHidden");
		}
		FluidMID = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, FluidMaterial), this);
		FluidStudy->SetVariableMaterial(TEXT("User.InkMaterial"), FluidMID);
		PostMID->SetVectorParameterValue(TEXT("VolumeMin"), FLinearColor::Black);
		PostMID->SetVectorParameterValue(TEXT("VolumeMax"), FLinearColor::Black);
		if (InkFlag(TEXT("QInkGas")))
		{
			FluidStudy->SetVariableFloat(TEXT("User.InkRate"), 0);
			FluidStudy->SetVariableInt(
				TEXT("User.ResolutionMaxAxis"), InkFlag(TEXT("QFluidFineGrid")) ? 320 : (InkFlag(TEXT("QFluidHiRes")) ? 256 : 192));
			FluidStudy->Activate(true);
		}
	}

	Flow = NewObject<UProceduralMeshComponent>(Player, TEXT("R_InkCurrents"));
	Flow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flow->SetCastShadow(false);
	Flow->SetAbsolute(true, true, true);
	Flow->RegisterComponent();
	Flow->SetWorldTransform(FTransform::Identity);
	FlowMID = UMaterialInstanceDynamic::Create(
		LoadObject<UMaterialInterface>(nullptr,
			bFluidTest ? TEXT("/Game/QPlay/FluidStudy/M_RDyeBurst.M_RDyeBurst") : TEXT("/Game/QPlay/M_RInkFlow_V20.M_RInkFlow_V20")),
		this);
	Flow->SetMaterial(0, FlowMID);
	Clouds = NewObject<UProceduralMeshComponent>(Player, TEXT("R_HandToSpaceInk"));
	Clouds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Clouds->SetCastShadow(false);
	Clouds->SetAbsolute(true, true, true);
	Clouds->RegisterComponent();
	Clouds->SetWorldTransform(FTransform::Identity);
	const bool bDetailTest = bFluidTest && InkFlag(TEXT("QFluidDetail"));
	CloudMID = UMaterialInstanceDynamic::Create(
		LoadObject<UMaterialInterface>(nullptr,
			bDetailTest ? TEXT("/Game/QPlay/FluidStudy/M_RDyeDetail.M_RDyeDetail") : TEXT("/Game/QPlay/M_RInkCloud_V20.M_RInkCloud_V20")),
		this);
	Clouds->SetMaterial(0, CloudMID);
	if (FluidMID)
	{
		FluidMID->SetScalarParameterValue(TEXT("DetailMode"), bDetailTest ? 1 : 0);
	}
	Petal = NewObject<UNiagaraComponent>(Player, TEXT("R_OnePetal"));
	Petal->SetAsset(
		LoadObject<UNiagaraSystem>(nullptr, TEXT("/TGQDrawFX/Awakening/Niagara/NS_SingleCherryPetal_V6.NS_SingleCherryPetal_V6")));
	Petal->SetAutoActivate(false);
	Petal->RegisterComponent();
	PetalMID = UMaterialInstanceDynamic::Create(
		LoadObject<UMaterialInterface>(nullptr, TEXT("/TGQDrawFX/Awakening/Materials/M_CherryPetal_V6.M_CherryPetal_V6")), this);
	Petal->SetVariableMaterial(TEXT("User.QMaterial"), PetalMID);
	Petal->SetVisibility(false);
}

void UTGInkAwakeningFX::SetAwakenTone(float Amount)
{
	if (auto* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Taegeuk/UI/Materials/MPC_UI.MPC_UI")))
	{
		if (auto* I = GetWorld()->GetParameterCollectionInstance(C))
		{
			I->SetScalarParameterValue(TEXT("Awaken"), Amount);
		}
	}
}

void UTGInkAwakeningFX::OnAwakening(bool bEnabled)
{
	if (!bEnabled)
	{
		if (bPlaying)
		{
			Finish();
		}
		return;
	}
	if (bPlaying || !Player)
	{
		return;
	}
	Controller = Cast<APlayerController>(Player->GetController());
	if (!Controller)
	{
		return;
	}
	bPlaying = true;
	SequenceTime = 0;
	bInkDyeStatsDone = false;
	bInkDyeSwap = false;
	InkDetails.Reset();
	DetailSimTime = 0;
	InkParcels.Reset();
	InkSimTime = 0;
	bInkBurstReleased = false;
	InkSurfaceMaxMs = 0;
	InkSurfaceMaxVertices = 0;
	bPressureReleased = false;
	PreviousView = Controller->GetViewTarget();
	SavedEye = Controller->PlayerCameraManager->GetCameraLocation();
	SavedRotation = Controller->PlayerCameraManager->GetCameraRotation();
	SavedFOV = Controller->PlayerCameraManager->GetFOVAngle();
	InkOrigin = Player->GetActorLocation() - FVector::UpVector * Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FluidStudy)
	{
		FluidStudy->SetVisibility(true);
		FluidDebugCache = nullptr;
		FluidDebugStage = 0;
		bFluidDebugDone = false;
		FluidStudy->SetWorldLocation(InkOrigin - FVector::UpVector * 100);
		FluidStudy->SetVariableVec3(TEXT("User.World Grid Extents"), FVector(600, 600, 500));
		FluidStudy->SetVariableInt(TEXT("User.Num Cells Max Axis"), InkFlag(TEXT("QFluidHiRes")) ? 192 : 128);
		FluidStudy->SetVariableInt(TEXT("User.Pressure Iterations"), 40);
		FluidStudy->SetVariableFloat(TEXT("User.Water Height"), 150.f);
		FluidStudy->SetVariableFloat(TEXT("User.InkRate"), 0);
		FluidStudy->SetVariableVec3(TEXT("User.InkGravity"), FVector::ZeroVector);
		FluidMID->SetVectorParameterValue(TEXT("GridCenter"), FLinearColor(InkOrigin + FVector::UpVector * 150));
		if (InkFlag(TEXT("QInkGas")))
		{
			FluidStudy->SetVariableVec3(TEXT("User.WorldSpaceSize"), FVector(600, 600, 500));
			FluidStudy->SetVariableInt(
				TEXT("User.ResolutionMaxAxis"), InkFlag(TEXT("QFluidFineGrid")) ? 320 : (InkFlag(TEXT("QFluidHiRes")) ? 256 : 192));
			FluidStudy->SetVariableBool(TEXT("User.DrawBounds"), false);
		}
		FluidStudy->Activate(true);
	}
	PostMID->SetVectorParameterValue(TEXT("AwakenOrigin"), FLinearColor(InkOrigin.X, InkOrigin.Y, InkOrigin.Z, 1));
	InkMotes.Reset();
	FRandomStream Seeds(12015);
	for (int32 I = 0; I < 140; ++I)
	{
		FInkMote M;
		M.Birth = 1.16f + I * .022f;
		M.Seed = Seeds.FRand();
		const float A = (I % 4) * PI * .5f + .35f + M.Seed * .4f;
		M.Direction = (Player->GetActorForwardVector() * FMath::Sin(A) * .9f + Player->GetActorRightVector() * FMath::Cos(A) * .9f +
			FVector::UpVector * (.50f + M.Seed * .30f))
						  .GetSafeNormal();
		InkMotes.Add(M);
	}
	Camera = GetWorld()->SpawnActor<ACameraActor>(SavedEye, SavedRotation);
	Camera->GetCameraComponent()->SetFieldOfView(SavedFOV);
	Controller->SetViewTarget(Camera);
	Player->GetCharacterMovement()->StopMovementImmediately();
	Controller->SetIgnoreMoveInput(true);
	Controller->SetIgnoreLookInput(true);
	Player->DisableInput(Controller);
	GetWorld()->GetTimerManager().PauseTimer(Player->AwakeningTimerHandle);
	if (auto* Seq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/QPlay/AS_R_InkAwakening_V9.AS_R_InkAwakening_V9")))
	{
		if (auto* Anim = Player->GetMesh()->GetAnimInstance())
		{
			Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), .12f, .18f, 1, 1);
		}
	}
	TArray<UPrimitiveComponent*> Parts;
	Player->GetComponents(Parts);
	bHeadWasHidden = Player->GetMesh()->IsBoneHiddenByName(TEXT("head"));
	CloseupParts.Reset();
	for (auto* Part : Parts)
	{
		if (Part != Player->GetMesh() &&
			(Part->GetName().Contains(TEXT("Head"), ESearchCase::IgnoreCase) ||
				Part->GetName().Contains(TEXT("Hair"), ESearchCase::IgnoreCase)))
		{
			CloseupParts.Add({Part, Part->IsVisible()});
		}
	}
	for (auto* Part : Parts)
	{
		if (Part != Flow && Part != Clouds && Part != Petal && Part != FluidStudy)
		{
			Stencils.Add({Part, Part->bRenderCustomDepth != 0, Part->CustomDepthStencilValue});
			Part->SetRenderCustomDepth(true);
			Part->SetCustomDepthStencilValue(7);
		}
	}
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (auto* M = It->GetMesh())
		{
			Stencils.Add({M, M->bRenderCustomDepth != 0, M->CustomDepthStencilValue});
			M->SetRenderCustomDepth(true);
			M->SetCustomDepthStencilValue(8);
		}
	}
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (*It != Player)
		{
			Suspended.Add({*It, It->CustomTimeDilation});
			It->CustomTimeDilation = 0;
		}
	}
	TArray<UUserWidget*> HUDWidgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(GetWorld(), HUDWidgets, UTGHUDWidget::StaticClass(), true);
	TArray<UUserWidget*> Notices;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(GetWorld(), Notices, UTGNoticeWidget::StaticClass(), true);
	Widgets.Reset();
	Widgets.Append(HUDWidgets);
	Widgets.Append(Notices);
	WidgetOpacity.Reset();
	for (UUserWidget* Widget : Widgets)
	{
		WidgetOpacity.Add(Widget->GetRenderOpacity());
	}
	SetAwakenTone(0);
	Post->bEnabled = true;
	Petal->SetForceSolo(true);
	Petal->SetAgeUpdateMode(ENiagaraAgeUpdateMode::DesiredAge);
	Petal->SetSeekDelta(1.f / 60);
	Petal->Activate(true);
	if (auto* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Taegeuk/Audio/Player/Cine/SW_Cine_Awakening.SW_Cine_Awakening")))
	{
		RVoice = UGameplayStatics::SpawnSound2D(this, Sound);
		UE_LOG(LogTemp, Display, TEXT("InkR audio V13: cue loaded, playing=%d"), IsValid(RVoice) ? 1 : 0);
	}
	UE_LOG(LogTemp, Display, TEXT("InkR started: grounded animation, paused awakening timer %.3f"),
		GetWorld()->GetTimerManager().GetTimerRemaining(Player->AwakeningTimerHandle));
}

void UTGInkAwakeningFX::TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, Tick, Fn);
	if (!bPlaying || !Player || !Controller)
	{
		return;
	}
	SequenceTime += Dt;
	const float T = SequenceTime;
	const FVector F = Player->GetActorForwardVector(), R = Player->GetActorRightVector(), Up = FVector::UpVector;
	const bool bDesignB = InkFlag(TEXT("QInkDesignB"));
	const FVector HandBone =
		FMath::Lerp(Player->GetMesh()->GetSocketLocation(TEXT("hand_l")), Player->GetMesh()->GetSocketLocation(TEXT("middle_01_l")), .55f);
	FVector Hand = HandBone;
	const FVector Head = Player->GetMesh()->GetSocketLocation(TEXT("head"));
	if (InkDyeA && InkDyeB)
	{
		if (DropletMID)
		{
			DropletMID->SetScalarParameterValue(TEXT("Clock"), T);
		}
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkDyeReadRT"), bInkDyeSwap ? InkDyeB : InkDyeA);
		FluidStudy->SetVariableTextureRenderTarget(TEXT("User.InkDyeWriteRT"), bInkDyeSwap ? InkDyeA : InkDyeB);
		if (FluidMID)
		{
			FluidMID->SetTextureParameterValue(TEXT("AdvectedField"), bInkDyeSwap ? InkDyeA : InkDyeB);
		}
		if (PostMID && InkFlag(TEXT("QInkInterface")))
		{
			PostMID->SetTextureParameterValue(TEXT("AdvectedField"), bInkDyeSwap ? InkDyeA : InkDyeB);
		}
		bInkDyeSwap = !bInkDyeSwap;
	}
	if (FluidStudy)
	{
		if (FluidMID)
		{
			FluidMID->SetScalarParameterValue(TEXT("Clock"), T);
		}
		const bool bGas = InkFlag(TEXT("QInkGas"));
		FluidStudy->SetVariableFloat(TEXT("User.InkRadius"), 4 + (bGas ? 14 : 14) * InkEase(1.2f, 1.95f, T));
		FluidStudy->SetVariableFloat(TEXT("User.InkRate"), (T >= 1.18f && T < 2.55f) ? (bGas ? 80.f : 9000.f) : 0.f);
		FluidStudy->SetVariableVec3(TEXT("User.InkSource"), Hand - FluidStudy->GetComponentLocation());
		FluidStudy->SetVariableVec3(TEXT("User.InkVelocity"), R * (FMath::Sin(T * 4) * 60) + Up * 35);
	}
	const FVector Elbow = Player->GetMesh()->GetSocketLocation(TEXT("lowerarm_l"));
	if (FluidStudy)
	{
		const float Dye = (T > 1.65f && T < 1.82f) || (T > 2.10f && T < 2.24f) ? 1.f : 0.f;
		const float Label = FMath::Clamp((T - 1.18f) / 1.37f, 0.f, 1.f);
		FluidStudy->SetVariableLinearColor(TEXT("User.InkTint"), FLinearColor(Dye, Label, .5f + .5f * FMath::Sin(T * 11.3f), 1));
	}
	if (InkFlag(TEXT("QInkTrajectory")))
	{
		const FVector Delta = HandBone - InkOrigin;
		UE_LOG(LogTemp, Display, TEXT("INKPATH %.6f %.5f %.5f %.5f"), T, FVector::DotProduct(Delta, R), FVector::DotProduct(Delta, F),
			Delta.Z);
	}

	if (!bPressureReleased)
	{
		const FVector HandCore = HandBone + F * 8 + Up * 3,
					  BodyCore = InkOrigin + F * (bDesignB ? 85 : (FluidStudy ? 95 : 16)) + R * (bDesignB ? 38 : 0) +
			Up * (bDesignB ? 135 : (FluidStudy ? 118 : 110));
		const float CoreTravel = InkFlag(TEXT("QInkInterface")) ? InkEase(1.85f, 2.67f, T) : InkEase(2.55f, 3.30f, T);
		PressureOrigin = FMath::Lerp(HandCore, BodyCore, CoreTravel);
	}
	if (T >= 3.58f)
	{
		bPressureReleased = true;
	}
	const FVector Core = PressureOrigin;
	if (InkDensityRT)
	{
		PostMID->SetVectorParameterValue(TEXT("NativeMin"), FLinearColor(FluidStudy->GetComponentLocation() + FVector(-300, -300, 0)));
		PostMID->SetVectorParameterValue(TEXT("NativeSize"), FLinearColor(600, 600, 500, 0));
		FluidMID->SetScalarParameterValue(TEXT("DetailMode"), 1);
	}
	if (FluidMID)
	{
		FluidMID->SetVectorParameterValue(TEXT("CoreWorld"), FLinearColor(Core));
		FluidMID->SetVectorParameterValue(TEXT("InkRight"), FLinearColor(R));
	}
	if (FluidStudy)
	{
		FluidStudy->SetVariableVec3(TEXT("User.InkControl"), FVector(T, 0, 0));
		FluidStudy->SetVariablePosition(TEXT("User.InkCore"), Core);
		FluidStudy->SetVariableVec3(TEXT("User.InkRight"), R);
	}
	if (FluidStudy && InkFlag(TEXT("QFluidMeasure")))
	{
		if (InkDyeA && InkDyeB && !bInkDyeStatsDone && T >= 2.4f)
		{
			bInkDyeStatsDone = true;
			for (UTextureRenderTargetVolume* Texture : {InkDyeA.Get(), InkDyeB.Get()})
			{
				auto* Resource = Texture->GameThread_GetRenderTargetResource();
				const FString Name = Texture->GetName();
				const FString ProbeDirectory = FPaths::ProjectSavedDir() / TEXT("QInkProbe");
				const bool bDumpMaterialCoordinates = InkFlag(TEXT("QInkInterface"));
				ENQUEUE_RENDER_COMMAND(ReadInkDyeStats)(
					[Resource, Name, T, ProbeDirectory, bDumpMaterialCoordinates](FRHICommandListImmediate& RHICmdList)
					{
						FRHITexture* RHITexture = Resource->GetRenderTargetTexture();
						if (!RHITexture)
						{
							return;
						}
						const FIntVector Size = RHITexture->GetSizeXYZ();
						TArray<FLinearColor> Values;
						if (!ReadInkVolumeFloat4(RHICmdList, RHITexture, Values))
						{
							UE_LOG(LogTemp, Error, TEXT("INK_VOLUME_READBACK_FAILED %s format=%d"), *Name, int32(RHITexture->GetFormat()));
							return;
						}
						if (bDumpMaterialCoordinates)
						{
							IFileManager::Get().MakeDirectory(*ProbeDirectory, true);
							const FString Stem = ProbeDirectory / Name;
							TArray<uint8> Bytes;
							Bytes.SetNumUninitialized(Values.Num() * sizeof(FLinearColor));
							FMemory::Memcpy(Bytes.GetData(), Values.GetData(), Bytes.Num());
							const bool bSaved = FFileHelper::SaveArrayToFile(Bytes, *(Stem + TEXT(".f32")));
							const FString Metadata = FString::Printf(
								TEXT(
									"{\"time\":%.6f,\"size\":[%d,%d,%d],\"channels\":\"r,g,b,a; semantics depend on transport shader\",\"bytes\":%d,\"saved\":%s}"),
								T, Size.X, Size.Y, Size.Z, Bytes.Num(), bSaved ? TEXT("true") : TEXT("false"));
							FFileHelper::SaveStringToFile(
								Metadata, *(Stem + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
							UE_LOG(LogTemp, Display, TEXT("MATERIAL_COORDINATE_PROBE %s"), *Metadata);
						}
						float Maximum = 0;
						double Sum = 0;
						int32 Nonzero = 0;
						int32 Above[6] = {};
						const float Levels[6] = {.05f, .1f, .2f, .4f, .8f, 1.2f};
						for (const auto& V : Values)
						{
							float D = V.R;
							Maximum = FMath::Max(Maximum, D);
							Sum += D;
							if (D > .001f)
							{
								++Nonzero;
							}
							for (int32 K = 0; K < 6; ++K)
							{
								if (D > Levels[K])
								{
									++Above[K];
								}
							}
						}
						UE_LOG(LogTemp, Display,
							TEXT(
								"DYE_PROBE %s t=%.3f size=%s count=%d nonzero=%d max=%.6f sum=%.3f above[.05,.1,.2,.4,.8,1.2]=%d,%d,%d,%d,%d,%d"),
							*Name, T, *Size.ToString(), Values.Num(), Nonzero, Maximum, Sum, Above[0], Above[1], Above[2], Above[3],
							Above[4], Above[5]);
						int32 WetCells = 0, RatioAbove[5] = {};
						double RatioSum = 0;
						const float RatioLevels[5] = {.25f, .35f, .45f, .55f, .75f};
						for (const auto& V : Values)
						{
							const float Medium = V.G;
							if (Medium <= .03f)
							{
								continue;
							}
							const float Ratio = V.R / Medium;
							++WetCells;
							RatioSum += Ratio;
							for (int32 K = 0; K < 5; ++K)
							{
								if (Ratio > RatioLevels[K])
								{
									++RatioAbove[K];
								}
							}
						}
						UE_LOG(LogTemp, Display, TEXT("PIGMENT_RATIO %s t=%.3f wet=%d mean=%.5f above[.25,.35,.45,.55,.75]=%d,%d,%d,%d,%d"),
							*Name, T, WetCells, WetCells ? RatioSum / WetCells : 0, RatioAbove[0], RatioAbove[1], RatioAbove[2],
							RatioAbove[3], RatioAbove[4]);
					});
			}
			FlushRenderingCommands();
		}
		static const float ProbeTimes[] = {2.4f, 2.85f, 3.45f, 3.65f, 3.85f};
		if (FluidDebugStage < UE_ARRAY_COUNT(ProbeTimes) && !FluidDebugCache && T >= ProbeTimes[FluidDebugStage])
		{
			FluidDebugCache = NewObject<UNiagaraSimCache>(this);
			FNiagaraSimCacheCreateParameters Params;
			Params.bAllowDataInterfaceCaching = false;
			FluidProbeTime = T;
			FluidProbeCore = Core;
			const bool bBegan = FluidDebugCache->BeginWrite(Params, FluidStudy);
			if (!bBegan || !FluidDebugCache->WriteFrame(FluidStudy))
			{
				UE_LOG(LogTemp, Warning, TEXT("FLUID_PROBE failed t=%.3f"), T);
				FluidDebugCache = nullptr;
				++FluidDebugStage;
			}
		}
		if (FluidDebugCache && T >= FluidProbeTime + .1f)
		{
			FluidDebugCache->EndWrite();
			TArray<FVector> Positions;
			const FName Emitter = FluidDebugCache->GetEmitterName(0);
			if (InkFlag(TEXT("QInkGas")) && FluidDebugStage == 0)
			{
				FluidDebugCache->ForEachEmitterAttribute(-1,
					[&](const FNiagaraSimCacheVariable& V)
					{
						const FString Name = V.Variable.GetName().ToString();
						if (Name.Contains(TEXT("GridCenter")) || Name.Contains(TEXT("WorldRenderGrid")) ||
							Name.Contains(TEXT("RenderDensity")) || Name.Contains(TEXT("LocalPivot")) || Name.Contains(TEXT("NumCells")) ||
							Name.Contains(TEXT("Visibility")))
						{
							TArray<float> Floats;
							TArray<FFloat16> Halfs;
							TArray<int32> Ints;
							FluidDebugCache->ReadAttribute(Floats, Halfs, Ints, V.Variable.GetName(), NAME_None, 0);
							FString Values;
							for (float Val : Floats)
							{
								Values += FString::Printf(TEXT(" %.3f"), Val);
							}
							for (int32 Val : Ints)
							{
								Values += FString::Printf(TEXT(" %d"), Val);
							}
							UE_LOG(LogTemp, Display, TEXT("GAS_PROBE %s =%s"), *Name, *Values);
						}
						return true;
					});
			}
			FluidDebugCache->ReadPositionAttribute(Positions, TEXT("Position"), Emitter, true, 0);
			TArray<double> Radii;
			FBox Bounds(ForceInit);
			for (const FVector& P : Positions)
			{
				Radii.Add(FVector::Dist(P, FluidProbeCore));
				Bounds += P;
			}
			Radii.Sort();
			if (Radii.Num())
			{
				UE_LOG(LogTemp, Display, TEXT("FLUID_PROBE t=%.3f particles=%d r50=%.2f r90=%.2f bounds=%s"), FluidProbeTime,
					Positions.Num(), Radii[Radii.Num() / 2], Radii[FMath::Min(Radii.Num() - 1, int32(Radii.Num() * .9))],
					*Bounds.ToString());
			}
			FluidDebugCache = nullptr;
			++FluidDebugStage;
		}
	}
	const float RevealTime = bDesignB ? 2.67f : (FluidStudy ? 2.30f : 2.67f);
	if (T < RevealTime)
	{
		FVector Close = Head + F * 9 + R * 5 + Up * 5;
		FVector Look = Hand + F * 2;
		if (T > 1.85f)
		{
			const float D = InkEase(1.85f, 2.25f, T);
			Close += F * D * 7 - R * D * 5;
			Look = FMath::Lerp(Look, (Hand + Player->GetMesh()->GetSocketLocation(TEXT("hand_r"))) * .5f, D * .7f);
		}
		const bool bPigmentStudy = InkDyeA != nullptr;
		const float HandReveal = FluidStudy ? (bPigmentStudy ? InkEase(1.35f, 2.12f, T) : InkEase(1.72f, 2.28f, T)) : 0.f;
		Close += (bPigmentStudy ? (F * 180 + R * 125 + Up * 35) : (F * 95 + R * 70 + Up * 20)) * HandReveal;
		const float Blend = InkEase(.22f, .52f, T);
		Camera->SetActorLocation(FMath::Lerp(SavedEye, Close, Blend));
		const FQuat Aim = (Look - Close).Rotation().Quaternion();
		Camera->SetActorRotation(FQuat::Slerp(SavedRotation.Quaternion(), Aim, Blend));
		Camera->GetCameraComponent()->SetFieldOfView(FMath::Lerp(SavedFOV, 48.f + HandReveal * 8, Blend));
		// 유체 연구 모드는 넓은 컷 전에 손에서 공간으로 번지는 먹을 보여 줌
		// 기본 연출은 클로즈업을 유지하다 2.67초에 컷을 넘김
	}
	else
	{
		const FVector Look = FluidStudy ? InkOrigin + F * 80 + Up * 125 : Player->GetActorLocation() + F * 32 + Up * 58;
		const float Return = InkEase(4.12f, 4.75f, T);
		const FVector Delta = SavedEye - Player->GetActorLocation();
		const float EndAngle = FMath::Atan2(FVector::DotProduct(Delta, R), FVector::DotProduct(Delta, F));
		const float StartAngle = EndAngle + (bDesignB ? .18f : (FluidStudy ? 1.65f : .30f)) -
			(bDesignB ? 0.f : (FluidStudy ? .45f : .28f)) * InkEase(FluidStudy ? 2.30f : 2.72f, 3.50f, T);
		const float Angle = StartAngle + FMath::FindDeltaAngleRadians(StartAngle, EndAngle) * Return;
		const float Push = InkEase(2.8f, 3.46f, T) * (1 - InkEase(3.58f, 3.83f, T)) * (bDesignB ? 23.f : (FluidStudy ? 55.f : 23.f));
		const float Radius = FMath::Lerp(480.f - Push, Delta.Size2D(), Return);
		FVector Pos = Player->GetActorLocation() + (F * FMath::Cos(Angle) + R * FMath::Sin(Angle)) * Radius +
			Up * FMath::Lerp(85.f, (float)Delta.Z, Return);
		const float Burst = InkEase(3.58f, 3.615f, T) * (1 - InkEase(3.615f, 3.85f, T));
		Pos += R * (FMath::Sin((T - 3.58f) * 70) * 2.3f * Burst) + Up * (FMath::Sin((T - 3.58f) * 93) * 1.1f * Burst);
		Camera->SetActorLocation(Pos);
		Camera->SetActorRotation(FQuat::Slerp((Look - Pos).Rotation().Quaternion(), SavedRotation.Quaternion(), InkEase(4.15f, 4.75f, T)));
		Camera->GetCameraComponent()->SetFieldOfView(FMath::Lerp(62.f, SavedFOV, InkEase(4.15f, 4.75f, T)) + Burst * 4.5f);
	}
	SetCloseupVisibility(T >= .38f && T < RevealTime + .05f && FVector::Dist(Camera->GetActorLocation(), Player->GetActorLocation()) < 145);
	if (FluidStudy && InkFlag(TEXT("QFluidSide")) && T >= 2.67f)
	{
		const FVector Look = InkOrigin + F * 100 + Up * 150;
		const FVector Pos = Look + R * 440 + Up * 100;
		Camera->SetActorLocation(Pos);
		Camera->SetActorRotation((Look - Pos).Rotation());
	}
	Hand = HandBone + (Camera->GetActorLocation() - HandBone).GetSafeNormal() * 2.6f;
	for (auto& M : InkMotes)
	{
		if (!M.bSpawned && T >= M.Birth)
		{
			M.Origin = Hand + M.Direction * 1.5f;
			M.bSpawned = true;
		}
	}
	int32 SX = 1, SY = 1;
	Controller->GetViewportSize(SX, SY);
	FVector2D HC, CC;
	Controller->ProjectWorldLocationToScreen(Hand, HC);
	Controller->ProjectWorldLocationToScreen(Core, CC);
	PostMID->SetVectorParameterValue(TEXT("HandCenter"), FLinearColor(HC.X / FMath::Max(SX, 1), HC.Y / FMath::Max(SY, 1), 0, 0));
	PostMID->SetVectorParameterValue(TEXT("Center"), FLinearColor(CC.X / FMath::Max(SX, 1), CC.Y / FMath::Max(SY, 1), 0, 0));
	PostMID->SetScalarParameterValue(TEXT("SequenceTime"), T);
	PostMID->SetVectorParameterValue(TEXT("VolumeRight"), FLinearColor(R.X, R.Y, R.Z, 0));
	PostMID->SetVectorParameterValue(TEXT("VolumeForward"), FLinearColor(F.X, F.Y, F.Z, 0));
	if (VolumeFrames.Num() > 1)
	{
		const float Frame = FMath::Clamp(T * 30.f, 0.f, float(VolumeFrames.Num() - 1));
		const int I = FMath::FloorToInt(Frame);
		PostMID->SetTextureParameterValue(TEXT("DensityA"), VolumeFrames[I]);
		PostMID->SetTextureParameterValue(TEXT("DensityB"), VolumeFrames[FMath::Min(I + 1, VolumeFrames.Num() - 1)]);
		PostMID->SetScalarParameterValue(TEXT("VolumeBlend"), Frame - I);
		const int J = FMath::Min(I + 1, VolumeFrames.Num() - 1);
		PostMID->SetVectorParameterValue(
			TEXT("VolumeAMin"), FLinearColor(InkVolumeBounds[I][0], InkVolumeBounds[I][1], InkVolumeBounds[I][2], 0));
		PostMID->SetVectorParameterValue(
			TEXT("VolumeAMax"), FLinearColor(InkVolumeBounds[I][3], InkVolumeBounds[I][4], InkVolumeBounds[I][5], 0));
		PostMID->SetVectorParameterValue(
			TEXT("VolumeBMin"), FLinearColor(InkVolumeBounds[J][0], InkVolumeBounds[J][1], InkVolumeBounds[J][2], 0));
		PostMID->SetVectorParameterValue(
			TEXT("VolumeBMax"), FLinearColor(InkVolumeBounds[J][3], InkVolumeBounds[J][4], InkVolumeBounds[J][5], 0));
		const FVector Low(FMath::Min(InkVolumeBounds[I][0], InkVolumeBounds[J][0]),
			FMath::Min(InkVolumeBounds[I][1], InkVolumeBounds[J][1]), FMath::Min(InkVolumeBounds[I][2], InkVolumeBounds[J][2]));
		const FVector High(FMath::Max(InkVolumeBounds[I][3], InkVolumeBounds[J][3]),
			FMath::Max(InkVolumeBounds[I][4], InkVolumeBounds[J][4]), FMath::Max(InkVolumeBounds[I][5], InkVolumeBounds[J][5]));
		PostMID->SetVectorParameterValue(TEXT("VolumeMin"), FLinearColor(Low.X, Low.Y, Low.Z, 0));
		PostMID->SetVectorParameterValue(TEXT("VolumeMax"), FLinearColor(High.X, High.Y, High.Z, 0));
	}

	PostMID->SetVectorParameterValue(TEXT("HandWorld"), FLinearColor(Hand.X, Hand.Y, Hand.Z, 1));
	PostMID->SetVectorParameterValue(TEXT("ElbowWorld"), FLinearColor(Elbow.X, Elbow.Y, Elbow.Z, 1));
	const FVector Emitter = InkMotes.Num() && InkMotes[0].bSpawned ? InkMotes[0].Origin : Hand;
	PostMID->SetVectorParameterValue(TEXT("InkSource"), FLinearColor(Emitter.X, Emitter.Y, Emitter.Z, 1));
	PostMID->SetVectorParameterValue(TEXT("CoreWorld"), FLinearColor(Core.X, Core.Y, Core.Z, 1));
	const FVector Eye = Camera->GetActorLocation();
	PostMID->SetVectorParameterValue(TEXT("CameraWorld"), FLinearColor(Eye.X, Eye.Y, Eye.Z, 1));
	const float Fall = InkEase(.35f, 1.10f, T);
	Petal->SetWorldLocation(
		Hand + Up * (19 * FMath::Pow(1 - Fall, 1.2f)) + F * (9 * (1 - Fall)) + R * (3 * FMath::Sin(Fall * 9) * (1 - Fall)));
	Petal->SetWorldRotation(FRotator(40 * (1 - Fall) + 10, 30 * Fall, 22 * FMath::Cos(Fall * 7) * (1 - Fall)));
	Petal->SetWorldScale3D(FVector(1.65f));
	Petal->SetVariableMaterial(TEXT("User.QMaterial"), PetalMID);
	Petal->SetVisibility(T >= .30f && T < 1.5f);
	Petal->SetDesiredAge(FMath::Max(.03f, T - .3f));
	PetalMID->SetScalarParameterValue(TEXT("PetalVisibility"), 1 - InkEase(1.20f, 1.48f, T));
	const float Alpha = (1 - InkEase(0, .30f, T)) + InkEase(4.25f, 4.75f, T);
	for (int32 I = 0; I < Widgets.Num(); ++I)
	{
		if (Widgets[I])
		{
			Widgets[I]->SetRenderOpacity(WidgetOpacity[I] * Alpha);
		}
	}
	SetAwakenTone(InkEase(1.25f, 1.50f, T));
	FlowMID->SetScalarParameterValue(TEXT("Clock"), T);
	CloudMID->SetScalarParameterValue(TEXT("Clock"), T);
	if (!FluidStudy)
	{
		AdvanceInk(T, Hand);
		DrawClouds();
		DrawFlow();
	}
	else if (T >= 3.58f)
	{
		DrawFlow();
	}
	if (FluidStudy && InkFlag(TEXT("QFluidDetail")))
	{
		AdvanceInkDetails(T, Hand);
		DrawInkDetails();
	}
	if (InkFlag(TEXT("QInkBackgroundCapture")))
	{
		UpdateInkBackground();
	}
	if (T >= 4.8f)
	{
		Finish();
	}
}

void UTGInkAwakeningFX::UpdateInkBackground()
{
	if (!Camera || !PostMID || !Controller)
	{
		return;
	}
	constexpr float Overscan = 1.35f;
	if (!InkBackgroundCapture)
	{
		int32 Width = 1920, Height = 1080;
		Controller->GetViewportSize(Width, Height);
		InkBackgroundTarget = NewObject<UTextureRenderTarget2D>(this);
		InkBackgroundTarget->RenderTargetFormat = RTF_RGBA16f;
		InkBackgroundTarget->ClearColor = FLinearColor::Black;
		InkBackgroundTarget->bAutoGenerateMips = false;
		InkBackgroundTarget->InitAutoFormat(
			FMath::Max(16, FMath::RoundToInt(Width * Overscan)), FMath::Max(16, FMath::RoundToInt(Height * Overscan)));
		InkBackgroundTarget->UpdateResourceImmediate(true);
		InkBackgroundCapture = NewObject<USceneCaptureComponent2D>(Player, TEXT("R_CleanOverscanBackground"));
		InkBackgroundCapture->bCaptureEveryFrame = false;
		InkBackgroundCapture->bCaptureOnMovement = false;
		InkBackgroundCapture->bAlwaysPersistRenderingState = true;
		InkBackgroundCapture->CaptureSource = SCS_FinalToneCurveHDR;
		InkBackgroundCapture->TextureTarget = InkBackgroundTarget;
		InkBackgroundCapture->RegisterComponent();
		// OnRegister가 표시 플래그를 아키타입 값으로 되돌리므로 등록 뒤에 꺼야 함
		// 안 그러면 캡처가 이 후처리 블렌더블을 거쳐 자기 검은 타깃을 되읽음
		InkBackgroundCapture->ShowFlags.SetPostProcessMaterial(false);
		InkBackgroundCapture->ShowFlags.SetMotionBlur(false);
		PostMID->SetTextureParameterValue(TEXT("BackgroundScene"), InkBackgroundTarget);
		PostMID->SetScalarParameterValue(TEXT("BackgroundOverscan"), Overscan);
		UE_LOG(LogTemp, Display, TEXT("INK_BACKGROUND_INIT %dx%d overscan=%.2f"), InkBackgroundTarget->SizeX, InkBackgroundTarget->SizeY,
			Overscan);
	}
	InkBackgroundCapture->HiddenActors.Reset();
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		InkBackgroundCapture->HiddenActors.Add(*It);
	}
	InkBackgroundCapture->SetWorldLocationAndRotation(Camera->GetActorLocation(), Camera->GetActorRotation());
	const float HalfFOV = FMath::DegreesToRadians(Camera->GetCameraComponent()->FieldOfView * .5f);
	InkBackgroundCapture->FOVAngle = FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(HalfFOV) * Overscan)) * 2.f;
	InkBackgroundCapture->bCameraCutThisFrame =
		InkBackgroundPreviousTime < 0.f || (InkBackgroundPreviousTime < 2.67f && SequenceTime >= 2.67f);
	const bool bWasPostEnabled = Post->bEnabled;
	Post->bEnabled = false;
	InkBackgroundCapture->CaptureScene();
	Post->bEnabled = bWasPostEnabled;
	PostMID->SetScalarParameterValue(TEXT("BackgroundReady"), 1.f);
	if (InkBackgroundPreviousTime < 0.f || (InkBackgroundPreviousTime < 3.46f && SequenceTime >= 3.46f))
	{
		UE_LOG(LogTemp, Display, TEXT("INK_BACKGROUND_CAPTURE t=%.3f hidden=%d camera=%s fov=%.3f"), SequenceTime,
			InkBackgroundCapture->HiddenActors.Num(), *Camera->GetActorLocation().ToString(), InkBackgroundCapture->FOVAngle);
		if (InkFlag(TEXT("QInkBackgroundProbe")))
		{
			TArray<FLinearColor> Pixels;
			const bool bRead = InkBackgroundTarget->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Pixels);
			double Sum = 0;
			float Peak = 0;
			for (const FLinearColor& Pixel : Pixels)
			{
				const float Value = Pixel.GetLuminance();
				Sum += Value;
				Peak = FMath::Max(Peak, Value);
			}
			UE_LOG(LogTemp, Display, TEXT("INK_BACKGROUND_PIXELS read=%d count=%d mean=%.6f peak=%.6f postmaterials=%d"), bRead,
				Pixels.Num(), Pixels.Num() ? Sum / Pixels.Num() : 0, Peak, InkBackgroundCapture->ShowFlags.PostProcessMaterial);
		}
	}
	InkBackgroundPreviousTime = SequenceTime;
}

FVector UTGInkAwakeningFX::MotePosition(const FInkMote& M, float Time) const
{
	const float Age = FMath::Max(FMath::Min(Time, 2.72f) - M.Birth, 0.f);
	const FVector Curl = FVector::CrossProduct(FVector::UpVector, M.Direction).GetSafeNormal();
	const FVector Out = M.Origin + M.Direction * (40 * Age + 160 * Age * Age) + Curl * (FMath::Sin(Age * 3 + M.Seed * 6) * Age * 34);
	const FVector C = PressureOrigin;
	if (Time >= 3.58f)
	{
		const float RT = Time - 3.58f;
		const FVector Dir = (Out - C).GetSafeNormal().RotateAngleAxis((M.Seed - .5f) * 50, FVector::UpVector);
		return C + Dir * (20 + RT * (680 + M.Seed * 430)) + FVector::UpVector * (RT * 80);
	}
	const float G = FMath::Pow(InkEase(2.72f, 3.46f, Time), 1.35f);
	return C + (Out - C).RotateAngleAxis(G * 120, FVector::UpVector) * FMath::Pow(1 - G, .72f);
}

void UTGInkAwakeningFX::DrawClouds()
{
	const float T = SequenceTime, RT = FMath::Max(T - 3.58f, 0.f);
	if (T < 3.58f || T > 4.05f)
	{
		Clouds->ClearAllMeshSections();
		return;
	}
	TArray<FVector> V;
	TArray<FVector2D> UV, Meta;
	TArray<int32> IX;
	const FVector Right = Camera->GetActorRightVector(), Up = Camera->GetActorUpVector();
	for (const auto& M : InkParcels)
	{
		if (M.Seed < .82f)
		{
			continue;
		}
		const FVector P = M.Position + Right * (FMath::Sin(M.Seed * 57) * 2.f) + Up * (FMath::Cos(M.Seed * 43) * 2.f);
		const float A = M.Seed * 2 * PI;
		const float Size = M.Radius * (.055f + M.Seed * .045f) * FMath::Lerp(1.f, .55f, InkEase(2.62f, 3.49f, T));
		const FVector X = (Right * FMath::Cos(A) + Up * FMath::Sin(A)) * Size, Y = (-Right * FMath::Sin(A) + Up * FMath::Cos(A)) * Size;
		const int N = V.Num();
		V.Append({P - X - Y, P + X - Y, P + X + Y, P - X + Y});
		UV.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)});
		const float Alpha = .70f * InkEase(1.84f, 2.02f, T) * (1 - InkEase(.12f, .44f, RT));
		for (int J = 0; J < 4; ++J)
		{
			Meta.Add(FVector2D(Alpha, M.Seed));
		}
		IX.Append({N, N + 1, N + 2, N, N + 2, N + 3});
	}
	Clouds->CreateMeshSection_LinearColor(0, V, IX, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
		TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
}

void UTGInkAwakeningFX::AdvanceInk(float TargetTime, const FVector& Hand)
{
	const FVector F = Player->GetActorForwardVector(), R = Player->GetActorRightVector(), U = FVector::UpVector;
	constexpr float Step = 1.f / 120.f;
	while (InkSimTime + Step <= TargetTime + .00001f)
	{
		InkSimTime += Step;
		const float T = InkSimTime;
		if (T < 1.84f || T >= 4.12f)
		{
			continue;
		}
		if (T >= 3.58f)
		{
			if (!bInkBurstReleased)
			{
				for (auto& P : InkParcels)
				{
					const float A = P.Seed * 2 * PI;
					const FVector Out = (R * FMath::Cos(A) + U * FMath::Sin(A) * .68f + F * FMath::Sin(P.Seed * 41) * .42f).GetSafeNormal();
					P.Velocity = Out * (720 + P.Seed * 480) + P.Velocity * .3f;
				}
				bInkBurstReleased = true;
			}
			for (auto& P : InkParcels)
			{
				P.Velocity -= P.Velocity * Step * 1.3f;
				P.Position += P.Velocity * Step;
			}
			continue;
		}
		const int32 Wanted = FMath::Clamp(FMath::FloorToInt((T - 1.84f) * 2160), 0, 1536);
		while (InkParcels.Num() < Wanted)
		{
			const int32 I = InkParcels.Num();
			FRandomStream S(15019 + I * 7919);
			FInkParcel P;
			P.Seed = S.FRand();
			P.Radius = S.FRandRange(13.f, 16.f);
			P.Position = Hand;
			const float Fan = -1.f + 2.f * (I % 48) / 47.f;
			P.Velocity = R * (Fan * 142 + FMath::Sin(Fan * 9) * 8) + F * (FMath::Sin(Fan * 3.0f) * 95 - 12 + FMath::Cos(Fan * 7) * 12) +
				U * (100 - 40 * Fan * Fan + FMath::Sin(Fan * 8) * 11);
			InkParcels.Add(P);
		}
		for (FInkParcel& P : InkParcels)
		{
			const FVector Q = (P.Position - InkOrigin) * .055f;
			const FVector Curl = R * (FMath::Sin(Q.Z + T * 1.4f) - FMath::Cos(Q.Y * .9f - T * .8f)) +
				F * (FMath::Sin(Q.X + T * 1.1f) - FMath::Cos(Q.Z * 1.1f + T)) +
				U * (FMath::Sin(Q.Y - T) - FMath::Cos(Q.X * .9f + T * 1.2f));
			const int ParcelIndex = int(&P - InkParcels.GetData());
			const float Across = float(ParcelIndex % 48) / 47.f, Layer = float(ParcelIndex / 48) / 31.f;
			const float G = InkEase(2.62f + Layer * .14f, 3.49f, T);
			const float A = -2.35f + Across * 4.7f + Layer * .35f;
			const FVector Target = PressureOrigin + R * (FMath::Cos(A) * 8) + U * (FMath::Sin(A) * 11) + F * ((Layer - .5f) * 12);
			const FVector D = Target - P.Position;
			const FVector Spiral = FVector::CrossProduct(F, D).GetSafeNormal() * 650 * G * (1 - G);
			const FVector LocalTurn =
				FVector::CrossProduct(U, P.Position - Hand) * 1.7f + FVector::CrossProduct(F, P.Position - Hand) * .8f;
			const FVector Free = Curl * 20 + LocalTurn + U * 5 - P.Velocity * .25f;
			const FVector Gather = D * (30 + G * 95) - P.Velocity * (8 + G * 13) + Spiral;
			P.Velocity += (Free * (1 - G) + Gather * G) * Step;
			P.Velocity = P.Velocity.GetClampedToMaxSize(260.f);
			P.Position += P.Velocity * Step;
		}
	}
}

void UTGInkAwakeningFX::DrawFlow()
{
	const float T = SequenceTime;
	if (T < 1.12f || T > 4.15f)
	{
		Flow->ClearAllMeshSections();
		return;
	}
	TArray<FVector> V;
	TArray<FVector2D> UV, Meta;
	TArray<int32> IX;
	const FVector F = Player->GetActorForwardVector(), Side = Player->GetActorRightVector(), Up = FVector::UpVector;
	const FVector HB =
		FMath::Lerp(Player->GetMesh()->GetSocketLocation(TEXT("hand_l")), Player->GetMesh()->GetSocketLocation(TEXT("middle_01_l")), .55f);
	const FVector Hand = HB + (Camera->GetActorLocation() - HB).GetSafeNormal() * 2.6f;
	const FVector C = PressureOrigin;
	const float G = InkEase(2.70f, 3.49f, T);
	const FVector Root = FMath::Lerp(Hand, C, G);
	auto Quad =
		[&](FVector A, FVector B, FVector D, FVector E, FVector2D Auv, FVector2D Buv, FVector2D Duv, FVector2D Euv, float Role, float Seed)
	{
		int32 N = V.Num();
		V.Append({A, B, D, E});
		UV.Append({Auv, Buv, Duv, Euv});
		for (int32 J = 0; J < 4; ++J)
		{
			Meta.Add(FVector2D(Seed, Role));
		}
		IX.Append({N, N + 1, N + 2, N, N + 2, N + 3});
	};
	{
		// 불규칙한 압력 전선 하나를 가는 살 대신 짧고 넓은 조각으로 그림
		const float RT = FMath::Max(T - 3.58f, 0.f), Radius = 14 + 760 * (1 - FMath::Exp(-RT * 9));
		// 질감 있는 휜 액체 부채꼴을 깊이 면마다 엇갈려 놓음. 정점마다 열리는 속도 · 깊이가 달라 평평한 카드처럼 커지지 않음
		// 부채꼴끼리 잇는 고리는 없고, 한 번의 충격으로 모든 부채꼴이 함께 퍼짐
		FRandomStream Fans(20417);
		constexpr int32 LongSteps = 12, WideSteps = 8;
		const bool bDropletsOnly = FluidStudy && InkFlag(TEXT("QFluidNoFan"));
		const bool bBurstVeins = FluidStudy && InkFlag(TEXT("QFluidBurstVeins"));
		const int32 FanCount = FluidStudy ? (bBurstVeins ? 16 : (bDropletsOnly ? 0 : 40)) : 28;
		for (int32 K = 0; K < FanCount; ++K)
		{
			const float A = K * 2 * PI / float(FanCount) + Fans.FRandRange(-.10f, .10f);
			const float Seed = Fans.FRand(), Speed = Fans.FRandRange(bBurstVeins ? 1450.f : 820.f, bBurstVeins ? 2150.f : 1550.f);
			const float Dist = 6 + Speed * RT / (1 + RT * 1.5f);
			const FVector Dir = (Side * FMath::Cos(A) + Up * FMath::Sin(A) * .76f + F * Fans.FRandRange(-.55f, .65f)).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(F, Dir).GetSafeNormal();
			const bool bBroad = FluidStudy && !bBurstVeins && (K % 3 == 0);
			const float Length = bBurstVeins
				? (10 + Dist * Fans.FRandRange(.45f, .8f))
				: 14 + Dist * Fans.FRandRange(FluidStudy ? (bBroad ? .24f : .14f) : .36f, FluidStudy ? (bBroad ? .52f : .42f) : .85f);
			const float Width = bBurstVeins
				? (1.2f + Dist * Fans.FRandRange(.012f, .030f))
				: 5 + Dist * Fans.FRandRange(FluidStudy ? (bBroad ? .16f : .04f) : .045f, FluidStudy ? (bBroad ? .25f : .10f) : .14f);
			const int32 StartVertex = V.Num();
			for (int32 J = 0; J <= WideSteps; ++J)
			{
				const float Y = float(J) / WideSteps, AcrossT = Y * 2 - 1;
				for (int32 I = 0; I <= LongSteps; ++I)
				{
					const float X = float(I) / LongSteps;
					const float Spread = .3f + .7f * FMath::Sin(X * PI);
					const float Bent = FMath::Sin(X * PI) * (Seed - .5f) * Dist * (bBurstVeins ? .04f : .25f);
					const float Pleat = FMath::Sin(Y * PI * 2 + Seed * 6) * FMath::Sin(X * PI) * Width * (bBurstVeins ? .12f : .8f);
					V.Add(C + Dir * (Dist + (X - .45f) * Length) + Across * (AcrossT * Width * Spread + Bent) + F * Pleat);
					UV.Add(FVector2D(X, Y));
					Meta.Add(FVector2D(Seed, 4.f));
					if (I < LongSteps && J < WideSteps)
					{
						const int32 Q = StartVertex + J * (LongSteps + 1) + I;
						IX.Append({Q, Q + 1, Q + LongSteps + 2, Q, Q + LongSteps + 2, Q + LongSteps + 1});
					}
				}
			}
		}
		FRandomStream Rand(14061);
		for (int32 K = 0; K < (bDropletsOnly ? 0 : 8); ++K)
		{
			const float A = K * 2 * PI / 8.f + Rand.FRandRange(-.12f, .12f);
			const FVector Dir = (Side * FMath::Cos(A) + Up * FMath::Sin(A) * .66f + F * Rand.FRandRange(-.60f, .35f)).GetSafeNormal();
			const float Speed = Rand.FRandRange(.72f, 1.15f), Seed = Rand.FRand();
			const FVector P = C + Dir * Radius * Speed;
			FVector Across = FVector::CrossProduct(Dir, Camera->GetActorForwardVector()).GetSafeNormal();
			const float L = (5 + Radius * .09f) * Rand.FRandRange(.6f, 1.3f), WW = (2 + Radius * .027f) * Rand.FRandRange(.65f, 1.4f);
			Quad(P - Dir * L - Across * WW, P + Dir * L - Across * WW, P + Dir * L + Across * WW, P - Dir * L + Across * WW,
				FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1), 2, Seed);
		}
		for (int32 I = 0; I < (InkFlag(TEXT("QInkDesignB")) ? 0 : (FluidStudy ? 96 : 140)); ++I)
		{
			const FVector Dir =
				(Side * Rand.FRandRange(-1, 1) + F * Rand.FRandRange(-1, 1) + Up * Rand.FRandRange(-.28f, .90f)).GetSafeNormal();
			const FVector Jitter = FluidStudy ? Rand.VRand() * Rand.FRandRange(3.f, 12.f) : FVector::ZeroVector;
			const FVector P = C + Jitter + Dir * (9 + RT * Rand.FRandRange(FluidStudy ? 500.f : 400.f, FluidStudy ? 900.f : 1100.f)) -
				Up * RT * RT * 110,
						  Across = FVector::CrossProduct(Dir, Camera->GetActorForwardVector()).GetSafeNormal();
			const float L = Rand.FRandRange(FluidStudy ? 1.6f : 1.2f, FluidStudy ? 4.f : 5.f) * (1 - RT),
						WW = Rand.FRandRange(FluidStudy ? .4f : .3f, 1.1f);
			Quad(P - Dir * L - Across * WW, P + Dir * L - Across * WW, P + Dir * L + Across * WW, P - Dir * L + Across * WW,
				FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1), 3, Rand.FRand());
		}
	}
	if (Flow->GetNumSections() > 0 && Flow->GetProcMeshSection(0)->ProcVertexBuffer.Num() == V.Num())
	{
		Flow->UpdateMeshSection_LinearColor(0, V, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	}
	else
	{
		Flow->CreateMeshSection_LinearColor(0, V, IX, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	}
}

void UTGInkAwakeningFX::AdvanceInkDetails(float TargetTime, const FVector& Hand)
{
	const FVector R = Player->GetActorRightVector(), F = Player->GetActorForwardVector(), U = FVector::UpVector;
	constexpr float Step = 1.f / 120.f;
	while (DetailSimTime + Step <= TargetTime + .00001f)
	{
		DetailSimTime += Step;
		const float T = DetailSimTime;
		if (T < 1.2f || T > 4.1f)
		{
			continue;
		}
		const int32 Wanted = FMath::Clamp(FMath::FloorToInt((FMath::Min(T, 2.55f) - 1.2f) * 660), 0, 891);
		while (InkDetails.Num() < Wanted)
		{
			FRandomStream Rand(31413 + InkDetails.Num() * 4723);
			FInkDetail P;
			P.Seed = Rand.FRand();
			P.Birth = T;
			const float Radius = 4 + 16 * InkEase(1.2f, 1.95f, T);
			P.Position = Hand + Rand.VRand() * Rand.FRandRange(.1f, 1.f) * Radius;
			P.Velocity = FVector::ZeroVector;
			InkDetails.Add(P);
		}
		for (auto& P : InkDetails)
		{
			const FVector D = P.Position - PressureOrigin;
			const float Radius = FMath::Max(float(D.Size()), 1.f);
			const FVector N = D / Radius;
			FVector Curl(FMath::Sin(D.Y * .045f + T) - FMath::Sin(D.Z * .04f + T), FMath::Sin(D.Z * .05f - T) - FMath::Sin(D.X * .045f - T),
				FMath::Sin(D.X * .035f + T * .8f) - FMath::Sin(D.Y * .04f + T * .8f));
			Curl += FVector(FMath::Sin(D.Y * .12f - T * 1.3f) - FMath::Sin(D.Z * .13f + T),
						FMath::Sin(D.Z * .11f + T) - FMath::Sin(D.X * .14f - T), FMath::Sin(D.X * .13f + T) - FMath::Sin(D.Y * .12f - T)) *
				.35f;
			const FVector Turn = FVector::CrossProduct(F, D);
			FVector Target = Curl * 55 + Turn * 1.65f + N * 95 * (1 - InkEase(25, 175, Radius));
			float Response = 4;
			if (T >= 2.72f && T < 3.58f)
			{
				const float G = InkEase(2.72f, 3.5f, T), V = FMath::Clamp(float(FVector::DotProduct(D, R) / 100), -1.f, 1.f);
				const FVector Fold = (R * V * 35 + F * FMath::Sin(V * 3.1f) * 15 + U * FMath::Sin(V * 2.5f) * 12) * G;
				const FVector FD = D - Fold;
				const float Dist = FMath::Max(float(FD.Size()), 1.f);
				Target = -FD / Dist * FMath::Clamp((Dist - FMath::Lerp(155.f, 18.f, G)) * 6, 0.f, 480.f) +
					Curl * FMath::Lerp(50.f, 16.f, G) + Turn * (3.2f * (1 - G));
				Response = 10;
			}
			else if (T >= 3.58f)
			{
				Target = N * 1300;
				Response = 30;
			}
			P.Velocity = FMath::Lerp(P.Velocity, Target, FMath::Min(Step * Response, 1.f));
			P.Position += P.Velocity * Step;
		}
	}
}

void UTGInkAwakeningFX::DrawInkDetails()
{
	const float T = SequenceTime;
	if (T < 1.2f || T > 4.1f)
	{
		Clouds->ClearAllMeshSections();
		return;
	}
	TArray<FVector> V;
	TArray<FVector2D> UV, Meta;
	TArray<int32> IX;
	const FVector F = Player->GetActorForwardVector();
	constexpr int Segments = 4;
	for (const auto& P : InkDetails)
	{
		const FVector Dir = P.Velocity.GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			continue;
		}
		FVector Across = FVector::CrossProduct(Dir, F).GetSafeNormal();
		if (Across.IsNearlyZero())
		{
			Across = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal();
		}
		const FVector Bend = FVector::CrossProduct(Dir, Across);
		const float Length = FMath::Clamp(float(P.Velocity.Size()) * .052f, 3.f, 19.f), Width = .65f + P.Seed * 2.1f;
		const float Alpha = InkEase(P.Birth, P.Birth + .12f, T) * (1 - InkEase(3.72f, 4.08f, T));
		const int Start = V.Num();
		for (int J = 0; J <= Segments; ++J)
		{
			const float X = float(J) / Segments;
			const FVector Center = P.Position + Dir * ((X - .5f) * Length) + Bend * (FMath::Sin(X * PI) * (P.Seed - .5f) * Length * .45f);
			const float W = Width * (.35f + .65f * FMath::Sin(X * PI));
			V.Add(Center - Across * W);
			V.Add(Center + Across * W);
			UV.Add(FVector2D(X, 0));
			UV.Add(FVector2D(X, 1));
			Meta.Add(FVector2D(Alpha, P.Seed));
			Meta.Add(FVector2D(Alpha, P.Seed));
			if (J < Segments)
			{
				const int A = Start + J * 2;
				IX.Append({A, A + 2, A + 3, A, A + 3, A + 1});
			}
		}
	}
	if (Clouds->GetNumSections() > 0 && Clouds->GetProcMeshSection(0)->ProcVertexBuffer.Num() == V.Num())
	{
		Clouds->UpdateMeshSection_LinearColor(0, V, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	}
	else
	{
		Clouds->CreateMeshSection_LinearColor(0, V, IX, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	}
}

void UTGInkAwakeningFX::SetCloseupVisibility(bool bClose)
{
	if (bHeadHiddenForShot == bClose)
	{
		return;
	}
	bHeadHiddenForShot = bClose;
	if (bClose)
	{
		Player->GetMesh()->HideBoneByName(TEXT("head"), EPhysBodyOp::PBO_None);
	}
	else if (!bHeadWasHidden)
	{
		Player->GetMesh()->UnHideBoneByName(TEXT("head"));
	}
	for (auto& V : CloseupParts)
	{
		if (auto* P = V.Part.Get())
		{
			P->SetVisibility(bClose ? false : V.bVisible);
		}
	}
}

void UTGInkAwakeningFX::Finish()
{
	if (PostMID)
	{
		PostMID->SetScalarParameterValue(TEXT("BackgroundReady"), 0.f);
	}
	InkBackgroundPreviousTime = -1.f;
	if (FluidStudy)
	{
		FluidStudy->DeactivateImmediate();
		FluidStudy->SetVisibility(false);
	}
	if (!bPlaying)
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("InkR V20 debris: parcels=%d maxVertices=%d maxCpuMs=%.3f"), InkParcels.Num(), InkSurfaceMaxVertices,
		InkSurfaceMaxMs);
	InkParcels.Reset();
	SetCloseupVisibility(false);
	bPlaying = false;
	Post->bEnabled = false;
	Flow->ClearAllMeshSections();
	Clouds->ClearAllMeshSections();
	InkMotes.Reset();
	Petal->SetVisibility(false);
	Petal->Deactivate();
	for (auto& S : Stencils)
	{
		if (auto* P = S.Part.Get())
		{
			P->SetRenderCustomDepth(S.bEnabled);
			P->SetCustomDepthStencilValue(S.Value);
		}
	}
	Stencils.Reset();
	for (auto& S : Suspended)
	{
		if (auto* A = S.Actor.Get())
		{
			A->CustomTimeDilation = S.Dilation;
		}
	}
	Suspended.Reset();
	for (int32 I = 0; I < Widgets.Num(); ++I)
	{
		if (Widgets[I])
		{
			Widgets[I]->SetRenderOpacity(WidgetOpacity[I]);
		}
	}
	Widgets.Reset();
	if (Controller)
	{
		Controller->SetViewTarget(PreviousView ? PreviousView : Player);
		Controller->SetIgnoreMoveInput(false);
		Controller->SetIgnoreLookInput(false);
		Player->EnableInput(Controller);
	}
	if (Camera)
	{
		Camera->Destroy();
		Camera = nullptr;
	}
	GetWorld()->GetTimerManager().UnPauseTimer(Player->AwakeningTimerHandle);
	SetAwakenTone(Player->bIsAwakened ? 1 : 0);
	UE_LOG(LogTemp, Display, TEXT("InkR finished at %.3f: camera/input restored, awakening timer %.3f"), SequenceTime,
		GetWorld()->GetTimerManager().GetTimerRemaining(Player->AwakeningTimerHandle));
}

void UTGInkAwakeningFX::EndPlay(const EEndPlayReason::Type Reason)
{
	Finish();
	if (IsValid(RVoice))
	{
		RVoice->Stop();
	}
	Super::EndPlay(Reason);
}

bool UTGInkAwakeningFX::ImportVolumeCache(const FString& Filename, int32 Size, int32 Count)
{
#if WITH_EDITOR
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Filename));
	if (!Reader)
	{
		UE_LOG(LogTemp, Error, TEXT("InkVolume could not read %s"), *Filename);
		return false;
	}
	const int64 FrameBytes = int64(Size) * Size * Size * 4;
	if (Size < 8 || Size > 192 || Count < 1 || Count > 240 || Reader->TotalSize() != FrameBytes * Count)
	{
		UE_LOG(LogTemp, Error, TEXT("InkVolume size mismatch actual=%lld expected=%lld grid=%d frames=%d"), Reader->TotalSize(),
			FrameBytes * Count, Size, Count);
		return false;
	}
	TArray<uint8> Raw;
	Raw.SetNumUninitialized(int32(FrameBytes));
	for (int I = 0; I < Count; ++I)
	{
		Reader->Serialize(Raw.GetData(), FrameBytes);
		if (Reader->IsError())
		{
			return false;
		}
		const FString Name = FString::Printf(TEXT("T_InkDensity_%03d"), I), PackageName = TEXT("/Game/QPlay/InkV20/") + Name;
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		auto* Texture = FindObject<UVolumeTexture>(Package, *Name);
		if (!Texture)
		{
			Texture = NewObject<UVolumeTexture>(Package, *Name, RF_Public | RF_Standalone);
		}
		Texture->SRGB = false;
		Texture->CompressionSettings = TC_VectorDisplacementmap;
		Texture->CompressionNone = true;
		Texture->MipGenSettings = TMGS_NoMipmaps;
		Texture->NeverStream = true;
		Texture->Filter = TF_Trilinear;
		Texture->AddressMode = TA_Clamp;
		Texture->Source.Init(Size, Size, Size, 1, TSF_BGRA8, Raw.GetData());
		Texture->UpdateResource();
		FTextureCompilingManager::Get().FinishCompilation({Texture});
		const FString Destination = FPaths::ProjectContentDir() / TEXT("QPlay/InkV20") / (Name + TEXT(".uasset"));
		Package->MarkPackageDirty();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_None;
		if (!UPackage::SavePackage(Package, Texture, *Destination, Args))
		{
			UE_LOG(LogTemp, Error, TEXT("InkVolume failed save %s"), *Destination);
			return false;
		}
		if (I % 16 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("InkR V20 import %d/%d"), I, Count);
		}
	}
	return true;
#else
	return false;
#endif
}
