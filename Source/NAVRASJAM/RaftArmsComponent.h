#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "RaftArmsComponent.generated.h"

class USkeletalMeshComponent;

/** Birinci şahısta görünen kollar. Gövdenin pozunu izler, kollardan başka her şeyi kameranın arkasında bir noktaya toplar. */
UCLASS()
class NAVRASJAM_API URaftArmsComponent : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	URaftArmsComponent(const FObjectInitializer& ObjectInitializer);

	/** Body'nin mesh'ini ve malzemelerini alır. */
	void CopyMesh(const USkeletalMeshComponent& Body);

	/**
	 * Body'nin bu karedeki pozunu alır. Omuzlar ShoulderShift kadar kayar, eller yerinde kalır, kol araya yeniden uzanır.
	 * Omuz görüşe girecekse altına iner: gövde gizli olduğu için kolun kesik ucu görünmesin.
	 * Eye kameranın mesh uzayındaki yeri, ViewSlope dikey görüş açısının yarısının tanjantı.
	 */
	void Follow(const USkeletalMeshComponent& Body, const FVector& ShoulderShift, const FTransform& Eye, double ViewSlope);

	/** Poz yalnızca Follow ile değişir; motorun kendi güncellemesi referans duruşuna döndürmesin. */
	virtual void RefreshBoneTransforms(FActorComponentTickFunction* TickFunction = nullptr) override;

private:
	struct FArm
	{
		int32 Clavicle = INDEX_NONE;
		int32 Upper = INDEX_NONE;
		int32 Lower = INDEX_NONE;
		int32 Hand = INDEX_NONE;
		int32 WristTwist = INDEX_NONE;
		int32 ForearmTwist = INDEX_NONE;

		bool Has(int32 Bone) const { return Bone == Upper || Bone == Lower || Bone == Hand || Bone == WristTwist || Bone == ForearmTwist; }
		bool IsValid() const { return Clavicle != INDEX_NONE && !Has(INDEX_NONE); }
	};

	/** Omuzu kaymış kolu Bones'a yazar. */
	static void PlaceArm(const FArm& Arm, const TArray<FTransform>& Pose, const FVector& ShoulderShift, const FTransform& Eye, double ViewSlope, TArray<FTransform>& Bones);

	FArm Arms[2];

	/** Kemik başına: kolun parçası mı? */
	TArray<bool> ArmBones;
};
