#include "RaftAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "BonePose.h"
#include "RaftCharacter.h"
#include "RaftModules.h"
#include "TwoBoneIK.h"

const FName FRaftHandOver::ModuleBone(TEXT("ik_hand_gun"));

namespace
{
	// Modül hareketteki yerinden çok uzaktaysa el ona uzanmaz, hareketteki yerinde kalır (cm, derece).
	constexpr double ReachNear = 55.0;
	constexpr double ReachFar = 90.0;
	constexpr double WristNear = 65.0;
	constexpr double WristFar = 110.0;

	// El kulptan kulpa geçerken parmakların ne kadar açıldığı.
	constexpr float OpenHand = 0.6f;

	// İpi tutan parmakların boğum başına kıvrılması (derece) ve avucun ortasının bileğe uzaklığı (cm).
	constexpr double FingerCurl = 48.0;
	constexpr double PalmLength = 8.0;

	// Bileğin dönüşünü ön kola yayan kemiklerin payı.
	constexpr double WristTwist = 0.66;
	constexpr double ForearmTwist = 0.33;

	// Yük taşırken gövde adımla birlikte döner ve basan ayağın üstüne yatar (ayaklar arası cm başına derece, en çok derece).
	constexpr double SwayTurn = 0.07;
	constexpr double SwayLean = 0.18;
	constexpr double MaxSway = 3.5;

	// Yan adımda bacakların gövdeden en çok ne kadar döneceği (derece) ve ne çabuk döneceği.
	constexpr double MaxLegTurn = 75.0;
	constexpr float LegTurnRate = 9.f;

	double FadeOut(double Near, double Far, double Value)
	{
		return 1.0 - FMath::SmoothStep(Near, Far, Value);
	}

	/** Grafiğin pozunu alır; modülü olması gereken yere, elleri de modülün üstüne koyar. */
	struct FRaftAnimProxy : public FAnimInstanceProxy
	{
		using FAnimInstanceProxy::FAnimInstanceProxy;

		FRaftHandOver HandOver;
		float Sway = 0.f;
		float LegTurn = 0.f;
		float RopeAlpha = 0.f;
		FVector RopeHands[2];

		virtual bool Evaluate(FPoseContext& Output) override
		{
			EvaluateAnimationNode(Output);
			if (HandOver.bActive)
			{
				CarryStep(Output.Pose);
				PlaceModule(Output.Pose);
			}
			else if (HandOver.HoldAlpha > 0.f)
			{
				HoldHandles(Output.Pose);
			}
			else if (RopeAlpha > 0.f)
			{
				HoldRope(Output.Pose);
			}
			return true;
		}

	private:
		static FCompactPoseBoneIndex Find(const FCompactPose& Pose, const TCHAR* Name, const TCHAR* Side = TEXT(""))
		{
			const FBoneContainer& Bones = Pose.GetBoneContainer();
			const int32 Index = Bones.GetPoseBoneIndexForBoneName(FName(FString(Name) + Side));
			return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
		}

		void CarryStep(FCompactPose& Pose) const
		{
			const FCompactPoseBoneIndex Pelvis = Find(Pose, TEXT("pelvis"));
			const FCompactPoseBoneIndex Spine = Find(Pose, TEXT("spine_02"));
			const FCompactPoseBoneIndex Left = Find(Pose, TEXT("foot_l"));
			const FCompactPoseBoneIndex Right = Find(Pose, TEXT("foot_r"));
			if (Pelvis == INDEX_NONE || Spine == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE)
			{
				return;
			}
			FCSPose<FCompactPose> Space;
			Space.InitPose(Pose);
			const auto Rotation = [&Space](FCompactPoseBoneIndex Bone) { return Space.GetComponentSpaceTransform(Bone).GetRotation(); };

			// Mesh uzayında +Y ileri, +Z yukarı, +X karakterin solu.
			const FVector Stride = Space.GetComponentSpaceTransform(Left).GetLocation() - Space.GetComponentSpaceTransform(Right).GetLocation();
			const double Turn = -FMath::Clamp(Stride.Y * SwayTurn, -MaxSway, MaxSway) * Sway;
			const double Lean = -FMath::Clamp(Stride.Z * SwayLean, -MaxSway, MaxSway) * Sway;
			const FQuat Body = FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Lean)) * Rotation(Spine);

			// Bacaklar yürüdüğü yöne döner, gövde ve modül yerinde kalır.
			const FQuat Legs(FVector::UpVector, FMath::DegreesToRadians(LegTurn));
			const FQuat Hips = Rotation(Pelvis);
			const FQuat Waist = Legs * Rotation(Pose.GetParentBoneIndex(Spine));
			Pose[Pelvis].SetRotation(Rotation(Pose.GetParentBoneIndex(Pelvis)).Inverse() * Legs * Hips);
			Pose[Spine].SetRotation(Waist.Inverse() * Body);
		}

		void PlaceModule(FCompactPose& Pose) const
		{
			const FCompactPoseBoneIndex ModuleIndex = Find(Pose, *FRaftHandOver::ModuleBone.ToString());
			const FCompactPoseBoneIndex Left = Find(Pose, TEXT("hand_l"));
			const FCompactPoseBoneIndex Right = Find(Pose, TEXT("hand_r"));
			const FCompactPoseBoneIndex GripIndex = Find(Pose, TEXT("ik_hand_r"));
			if (ModuleIndex == INDEX_NONE || Left == INDEX_NONE || Right == INDEX_NONE || GripIndex == INDEX_NONE)
			{
				return;
			}

			FCSPose<FCompactPose> Space;
			Space.InitPose(Pose);
			const FTransform LeftHand = Space.GetComponentSpaceTransform(Left);
			const FTransform RightHand = Space.GetComponentSpaceTransform(Right);

			// Harekette ik_hand_r sağ elin modüle göre yerini tutar. Modül elden hesaplanır, çünkü ayak IK'si gövdeyi kaydırır.
			const FTransform InHand = HandOver.bFromMotion ? Space.GetLocalSpaceTransform(GripIndex).Inverse() : HandOver.InHand;
			const FTransform Moving = InHand * RightHand;

			// Modülün orijini gövdenin dışında olabiliyor; ellerin ortası düz gitsin, modül onun etrafında dönsün.
			const FVector Pivot = Moving.InverseTransformPosition((LeftHand.GetLocation() + RightHand.GetLocation()) * 0.5);
			const auto Between = [this, &Moving, &Pivot](const FTransform& Place)
			{
				const FQuat Rotation = FQuat::Slerp(Moving.GetRotation(), Place.GetRotation(), HandOver.PlaceAlpha);
				const FVector Point = FMath::Lerp(Moving.TransformPosition(Pivot), Place.TransformPosition(Pivot), HandOver.PlaceAlpha);
				return FTransform(Rotation, Point - Rotation.RotateVector(Pivot));
			};
			// Eller modüle göre hareketteki yerlerini korur. Başka yandan alınan modül ellerin arasında kendi ekseninde döner, elden kopmaz.
			const FTransform Held = Between(FTransform(FQuat(FVector::UpVector, HandOver.Turn)) * HandOver.Place);
			const FTransform Module = FTransform(FQuat(FVector::UpVector, -HandOver.Turn * HandOver.PlaceAlpha)) * Held;

			if (HandOver.Reach > 0.f)
			{
				ReachFor(Pose, Space, TEXT("_l"), LeftHand.GetRelativeTransform(Moving) * Held, HandOver.Reach, /*bFade=*/true);
				ReachFor(Pose, Space, TEXT("_r"), RightHand.GetRelativeTransform(Moving) * Held, HandOver.Reach, /*bFade=*/true);
			}

			Space.SetComponentSpaceTransform(ModuleIndex, Module);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Space, Pose);
		}

		/** Kumandadaki eller tuttukları parçayla birlikte gider. */
		void HoldHandles(FCompactPose& Pose) const
		{
			static const TCHAR* const Sides[] = {TEXT("_l"), TEXT("_r")};
			static const TCHAR* const Fingers[] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb")};
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Open = HandOver.Handles[Side].Open * OpenHand;
				for (const TCHAR* Finger : Fingers)
				{
					for (int32 Joint = 1; Open > 0.f && Joint <= 3; ++Joint)
					{
						const FCompactPoseBoneIndex Bone = Find(Pose, *FString::Printf(TEXT("%s_0%d"), Finger, Joint), Sides[Side]);
						if (Bone != INDEX_NONE)
						{
							Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Pose.GetRefPose(Bone).GetRotation(), Open));
						}
					}
				}
			}

			FCSPose<FCompactPose> Space;
			Space.InitPose(Pose);
			const FCompactPoseBoneIndex Spine = Find(Pose, TEXT("spine_02"));
			if (Spine != INDEX_NONE)
			{
				FTransform Body = Space.GetComponentSpaceTransform(Spine);
				Body.SetRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-HandOver.Lean * HandOver.HoldAlpha)) * Body.GetRotation());
				Space.SetComponentSpaceTransform(Spine, Body);
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FCompactPoseBoneIndex Grip = Find(Pose, TEXT("ik_hand"), Sides[Side]);
				if (HandOver.Handles[Side].bHeld && Grip != INDEX_NONE)
				{
					ReachFor(Pose, Space, Sides[Side], Space.GetLocalSpaceTransform(Grip) * HandOver.Handles[Side].Place, HandOver.HoldAlpha, /*bFade=*/false);
				}
			}
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Space, Pose);
		}

		/** İki el ipi tutar: bilek ön kolun doğrultusunda kalır, parmaklar kapanır. */
		void HoldRope(FCompactPose& Pose) const
		{
			static const TCHAR* const Sides[] = {TEXT("_l"), TEXT("_r")};
			static const TCHAR* const Fingers[] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};
			for (const TCHAR* Side : Sides)
			{
				for (const TCHAR* Finger : Fingers)
				{
					for (int32 Joint = 1; Joint <= 3; ++Joint)
					{
						const FCompactPoseBoneIndex Bone = Find(Pose, *FString::Printf(TEXT("%s_0%d"), Finger, Joint), Side);
						if (Bone != INDEX_NONE)
						{
							Pose[Bone].SetRotation(Pose[Bone].GetRotation() * FQuat(FVector::UpVector, FMath::DegreesToRadians(FingerCurl * RopeAlpha)));
						}
					}
				}
			}
			FCSPose<FCompactPose> Space;
			Space.InitPose(Pose);
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FCompactPoseBoneIndex Lower = Find(Pose, TEXT("lowerarm"), Sides[Side]);
				const FCompactPoseBoneIndex Hand = Find(Pose, TEXT("hand"), Sides[Side]);
				if (Lower == INDEX_NONE || Hand == INDEX_NONE)
				{
					continue;
				}
				// İp avucun içinden geçsin diye bilek ipin gerisinde durur.
				const FVector Shoulder = Space.GetComponentSpaceTransform(Find(Pose, TEXT("upperarm"), Sides[Side])).GetLocation();
				const FVector Wrist = RopeHands[Side] - (RopeHands[Side] - Shoulder).GetSafeNormal() * PalmLength;
				const FQuat Before = Space.GetComponentSpaceTransform(Lower).GetRotation();
				const FQuat Relative = Before.Inverse() * Space.GetComponentSpaceTransform(Hand).GetRotation();
				ReachFor(Pose, Space, Sides[Side], FTransform(Space.GetComponentSpaceTransform(Hand).GetRotation(), Wrist), RopeAlpha, /*bFade=*/false);
				FTransform Placed = Space.GetComponentSpaceTransform(Hand);
				Placed.SetRotation(Space.GetComponentSpaceTransform(Lower).GetRotation() * Relative);
				Space.SetComponentSpaceTransform(Hand, Placed);
			}
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Space, Pose);
		}

		/** Eli Target'a götürür. bFade: çok uzaktaki hedefe uzanmaz. */
		void ReachFor(const FCompactPose& Pose, FCSPose<FCompactPose>& Space, const TCHAR* Side, const FTransform& Target, double Reach, bool bFade) const
		{
			const FCompactPoseBoneIndex UpperIndex = Find(Pose, TEXT("upperarm"), Side);
			const FCompactPoseBoneIndex LowerIndex = Find(Pose, TEXT("lowerarm"), Side);
			const FCompactPoseBoneIndex HandIndex = Find(Pose, TEXT("hand"), Side);
			if (UpperIndex == INDEX_NONE || LowerIndex == INDEX_NONE)
			{
				return;
			}
			FTransform Upper = Space.GetComponentSpaceTransform(UpperIndex);
			FTransform Lower = Space.GetComponentSpaceTransform(LowerIndex);
			FTransform Hand = Space.GetComponentSpaceTransform(HandIndex);
			const FTransform Wrist = Hand.GetRelativeTransform(Lower);

			const double Weight = Reach * (bFade ? FadeOut(ReachNear, ReachFar, FVector::Dist(Hand.GetLocation(), Target.GetLocation())) : 1.0);
			const double Angle = FMath::RadiansToDegrees(Hand.GetRotation().AngularDistance(Target.GetRotation()));
			const FVector Effector = FMath::Lerp(Hand.GetLocation(), Target.GetLocation(), Weight);
			const FQuat Rotation = FQuat::Slerp(Hand.GetRotation(), Target.GetRotation(), Weight * (bFade ? FadeOut(WristNear, WristFar, Angle) : 1.0));

			// Dirsek hareketteki yanına bükülü kalsın.
			const FVector Elbow = Lower.GetLocation() * 2.0 - (Upper.GetLocation() + Hand.GetLocation()) * 0.5;
			AnimationCore::SolveTwoBoneIK(Upper, Lower, Hand, Elbow, Effector, /*bAllowStretching=*/false, 1.0, 1.0);
			Hand.SetRotation(Rotation);

			const FBoneTransform Arm[] = {FBoneTransform(UpperIndex, Upper), FBoneTransform(LowerIndex, Lower), FBoneTransform(HandIndex, Hand)};
			Space.LocalBlendCSBoneTransforms(Arm, 1.f);

			FQuat Swing, Twist;
			(Hand.GetRelativeTransform(Lower).GetRotation() * Wrist.GetRotation().Inverse()).ToSwingTwist(Wrist.GetLocation().GetSafeNormal(), Swing, Twist);
			TwistForearm(Pose, Space, TEXT("lowerarm_twist_01"), Side, LowerIndex, Twist, WristTwist);
			TwistForearm(Pose, Space, TEXT("lowerarm_twist_02"), Side, LowerIndex, Twist, ForearmTwist);
		}

		static void TwistForearm(const FCompactPose& Pose, FCSPose<FCompactPose>& Space, const TCHAR* Name, const TCHAR* Side, FCompactPoseBoneIndex LowerIndex, const FQuat& Twist, double Share)
		{
			const FCompactPoseBoneIndex Index = Find(Pose, Name, Side);
			if (Index == INDEX_NONE)
			{
				return;
			}
			const FTransform Lower = Space.GetComponentSpaceTransform(LowerIndex);
			FTransform Local = Space.GetComponentSpaceTransform(Index).GetRelativeTransform(Lower);
			Local.SetRotation(FQuat::Slerp(FQuat::Identity, Twist, Share) * Local.GetRotation());
			Space.SetComponentSpaceTransform(Index, Local * Lower);
		}
	};
}

FAnimInstanceProxy* URaftAnimInstance::CreateAnimInstanceProxy()
{
	return new FRaftAnimProxy(this);
}

void URaftAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// Animasyon düzenleyicisinde karakter yoktur; o zaman eller boş sayılır.
	const ARaftCharacter* Player = Cast<ARaftCharacter>(TryGetPawnOwner());
	const ARaftModule* Module = Player ? Player->GetCarriedModule() : nullptr;
	if (Module && Module->GetGrip().Hold)
	{
		CarryPose = Module->GetGrip().Hold;
	}
	const float Target = Module ? 1.f : 0.f;
	CarryAlpha = CarryBlendTime > 0.f ? FMath::FInterpConstantTo(CarryAlpha, Target, DeltaSeconds, 1.f / CarryBlendTime) : Target;

	const FVector Velocity = Module ? Player->GetActorTransform().InverseTransformVectorNoScale(Player->GetVelocity()) : FVector::ZeroVector;
	const double Pace = FMath::Min(1.0, Velocity.Size2D() / 200.0);
	Sway = FMath::FInterpConstantTo(Sway, Pace, DeltaSeconds, 5.f);
	const double Heading = Pace > 0.1 ? FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X)) : 0.0;
	LegTurn = FMath::FInterpTo(LegTurn, FMath::Clamp(Heading, -MaxLegTurn, MaxLegTurn), DeltaSeconds, LegTurnRate);

	FRaftAnimProxy& Proxy = GetProxyOnGameThread<FRaftAnimProxy>();
	Proxy.HandOver = Player ? Player->GetHandOver() : FRaftHandOver();
	if (Proxy.HandOver.bRope)
	{
		RopeHands[0] = Proxy.HandOver.RopeHands[0];
		RopeHands[1] = Proxy.HandOver.RopeHands[1];
	}
	RopeAlpha = FMath::FInterpConstantTo(RopeAlpha, Proxy.HandOver.bRope ? 1.f : 0.f, DeltaSeconds, 7.f);
	Proxy.RopeAlpha = RopeAlpha;
	Proxy.RopeHands[0] = RopeHands[0];
	Proxy.RopeHands[1] = RopeHands[1];
	Proxy.Sway = Sway;
	Proxy.LegTurn = LegTurn;
}
