#include "RaftArmsComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "TwoBoneIK.h"

namespace
{
	// Omuz kayınca kol boyunun en çok bu kadarına kadar açılır.
	constexpr double MaxReach = 0.93;

	// Omuz görüşün alt kenarından en az bu kadar aşağıda durur (cm).
	constexpr double ShoulderMargin = 14.0;

	// Omuz inince kol yetişmezse üst kol uzar; dirsek yine de bu kadar bükülü kalır.
	constexpr double StretchedReach = 0.97;

	// Gizlenen kemiklerin toplandığı yer, kamera uzayında: hep görüşün dışında.
	const FVector Fold(-40.0, 0.0, -60.0);
}

URaftArmsComponent::URaftArmsComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bStartWithTickEnabled = false; // Pozu gövdeden alır, kendi hesaplayacağı bir şey yok.
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // Tick kapalıyken poz ancak böyle çizime gider.
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCastShadow(false); // Gölgeyi gizli gövde düşürüyor.
	SetOnlyOwnerSee(true);
	SetVisibility(false);
	BoundsScale = 2.f;
}

void URaftArmsComponent::CopyMesh(const USkeletalMeshComponent& Body)
{
	USkeletalMesh* Mesh = Body.GetSkeletalMeshAsset();
	SetSkinnedAssetAndUpdate(Mesh);
	for (int32 Index = 0; Index < Body.GetNumMaterials(); ++Index)
	{
		SetMaterial(Index, Body.GetMaterial(Index));
	}

	ArmBones.Reset();
	if (Mesh)
	{
		const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
		for (int32 Index = 0; Index < Bones.GetNum(); ++Index)
		{
			const FName Name = Bones.GetBoneName(Index);
			const int32 Parent = Bones.GetParentIndex(Index);
			ArmBones.Add(Name == TEXT("upperarm_l") || Name == TEXT("upperarm_r") || (Parent != INDEX_NONE && ArmBones[Parent]));
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const TCHAR* End = Side == 0 ? TEXT("_l") : TEXT("_r");
			const auto Find = [&Bones, End](const TCHAR* Name) { return Bones.FindBoneIndex(FName(FString(Name) + End)); };
			Arms[Side] = {Find(TEXT("clavicle")), Find(TEXT("upperarm")), Find(TEXT("lowerarm")), Find(TEXT("hand")), Find(TEXT("lowerarm_twist_01")), Find(TEXT("lowerarm_twist_02"))};
		}
	}
}

void URaftArmsComponent::RefreshBoneTransforms(FActorComponentTickFunction* TickFunction)
{
}

void URaftArmsComponent::PlaceArm(const FArm& Arm, const TArray<FTransform>& Pose, const FVector& ShoulderShift, const FTransform& Eye, double ViewSlope, TArray<FTransform>& Bones)
{
	FTransform Upper = Pose[Arm.Upper];
	FTransform Lower = Pose[Arm.Lower];
	FTransform Hand = Pose[Arm.Hand];
	const FVector HandAt = Hand.GetLocation();
	const FVector Bend = Lower.GetLocation() - (Upper.GetLocation() + HandAt) * 0.5;

	// Kol yetişmeyecekse omuz ele yaklaşır, el tuttuğu yerden kopmaz.
	const double UpperLength = FVector::Dist(Upper.GetLocation(), Lower.GetLocation());
	const double LowerLength = FVector::Dist(Lower.GetLocation(), HandAt);
	const double Longest = FMath::Max((UpperLength + LowerLength) * MaxReach, FVector::Dist(Upper.GetLocation(), HandAt));
	FVector Shoulder = HandAt + (Upper.GetLocation() + ShoulderShift - HandAt).GetClampedToMaxSize(Longest);
	const FVector InView = Eye.InverseTransformPositionNoScale(Shoulder);
	Shoulder -= Eye.GetUnitAxis(EAxis::Z) * FMath::Max(InView.Z + FMath::Max(InView.X, 0.0) * ViewSlope + ShoulderMargin, 0.0);
	const double Stretch = FMath::Max((FVector::Dist(Shoulder, HandAt) / StretchedReach - LowerLength) / UpperLength, 1.0);

	const FVector Moved = Shoulder - Upper.GetLocation();
	Lower.AddToTranslation((Lower.GetLocation() - Upper.GetLocation()) * (Stretch - 1.0));
	Hand.SetLocation(Lower.GetLocation() + HandAt - Pose[Arm.Lower].GetLocation());
	Upper.AddToTranslation(Moved);
	Lower.AddToTranslation(Moved);
	Hand.AddToTranslation(Moved);
	AnimationCore::SolveTwoBoneIK(Upper, Lower, Hand, (Shoulder + HandAt) * 0.5 + Bend, HandAt, /*bAllowStretching=*/false, 1.0, 1.0);
	Hand.SetRotation(Pose[Arm.Hand].GetRotation());
	Upper.SetScale3D(FVector(Stretch, 1.0, 1.0)); // Kemik X boyunca uzanır.

	Bones[Arm.Upper] = Upper;
	Bones[Arm.Lower] = Lower;
	Bones[Arm.Hand] = Hand;
	Bones[Arm.Clavicle].SetLocation(Shoulder); // Omuz derisi göze doğru çekilmesin.

	// Bilek dönüşü ön kola yayılır.
	const FTransform Wrist = Pose[Arm.Hand].GetRelativeTransform(Pose[Arm.Lower]);
	FQuat Swing, Twist;
	(Hand.GetRelativeTransform(Lower).GetRotation() * Wrist.GetRotation().Inverse()).ToSwingTwist(Wrist.GetLocation().GetSafeNormal(), Swing, Twist);
	for (const TPair<int32, double>& Part : {TPair<int32, double>(Arm.WristTwist, 0.66), TPair<int32, double>(Arm.ForearmTwist, 0.33)})
	{
		FTransform Local = Pose[Part.Key].GetRelativeTransform(Pose[Arm.Lower]);
		Local.SetRotation(FQuat::Slerp(FQuat::Identity, Twist, Part.Value) * Local.GetRotation());
		Bones[Part.Key] = Local * Lower;
	}
}

void URaftArmsComponent::Follow(const USkeletalMeshComponent& Body, const FVector& ShoulderShift, const FTransform& Eye, double ViewSlope)
{
	const TArray<FTransform>& Pose = Body.GetComponentSpaceTransforms();
	TArray<FTransform>& Bones = GetEditableComponentSpaceTransforms();
	if (Pose.Num() != Bones.Num() || Pose.Num() != ArmBones.Num() || !Arms[0].IsValid() || !Arms[1].IsValid())
	{
		return;
	}
	const FVector Hidden = Eye.TransformPositionNoScale(Fold);
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		if (!ArmBones[Index])
		{
			Bones[Index] = FTransform(Pose[Index].GetRotation(), Hidden, FVector::ZeroVector);
		}
	}
	const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
	for (const FArm& Arm : Arms)
	{
		PlaceArm(Arm, Pose, ShoulderShift, Eye, ViewSlope, Bones);
	}
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		// Parmaklar ve üst kol burulmaları bağlı oldukları kemikle gider.
		if (ArmBones[Index] && !Arms[0].Has(Index) && !Arms[1].Has(Index))
		{
			const int32 Parent = Skeleton.GetParentIndex(Index);
			Bones[Index] = Pose[Index].GetRelativeTransform(Pose[Parent]) * Bones[Parent];
		}
	}
	bNeedToFlipSpaceBaseBuffers = true;
	FinalizeBoneTransform();
	UpdateBounds();
	MarkRenderTransformDirty();
	MarkRenderDynamicDataDirty();
}
