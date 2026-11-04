#include "PlayerBodyPose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "TwoBoneIK.h"

namespace
{
	const FName HeadBone(TEXT("head"));

	/** Finger joints of one hand that curl around the held item, and the thumb joints that bend less. */
	void FindFingers(const USkeletalMeshComponent* Mesh, bool bLeft, TArray<int32>& OutFingers, TArray<int32>& OutThumbs)
	{
		static const TCHAR* Fingers[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
		const TCHAR* Side = bLeft ? TEXT("l") : TEXT("r");
		for (const TCHAR* Finger : Fingers)
			for (int32 Joint = 1; Joint <= 3; ++Joint)
				OutFingers.Add(Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("%s_%02d_%s"), Finger, Joint, Side))));
		for (int32 Joint = 2; Joint <= 3; ++Joint)
			OutThumbs.Add(Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("thumb_%02d_%s"), Joint, Side))));
	}

	/**
	 *  Writes new component-space transforms for some bones and moves every bone below them along.
	 *  Bones under RefPoseRoot take their reference pose instead of the animation, with Curls applied in their own space
	 */
	void Propagate(USkeletalMeshComponent* Mesh, TArray<FTransform>& Pose, const TMap<int32, FTransform>& Targets,
		const TMap<int32, FQuat>& Curls = {}, int32 RefPoseRoot = INDEX_NONE)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const TArray<FTransform>& RefPose = Skeleton.GetRefBonePose();
		int32 First = Pose.Num();
		for (const auto& Pair : Targets) First = FMath::Min(First, Pair.Key);
		const TArray<FTransform> Before = Pose;
		TBitArray<> Moved(false, Pose.Num()), FromRefPose(false, Pose.Num());
		// 뼈 순서는 항상 부모가 자식보다 앞입니다.
		for (int32 Bone = First; Bone < Pose.Num() && Bone < Skeleton.GetNum(); ++Bone)
		{
			const int32 Parent = Skeleton.GetParentIndex(Bone);
			if (Bone == RefPoseRoot || (Parent != INDEX_NONE && FromRefPose[Parent])) FromRefPose[Bone] = true;
			if (const FTransform* Target = Targets.Find(Bone))
			{
				Pose[Bone] = *Target;
				Moved[Bone] = true;
				continue;
			}
			if (Parent == INDEX_NONE || !Moved[Parent]) continue;
			const FTransform Local = FromRefPose[Bone] ? RefPose[Bone] : Before[Bone].GetRelativeTransform(Before[Parent]);
			const FQuat* Curl = Curls.Find(Bone);
			Pose[Bone] = (Curl ? FTransform(*Curl) : FTransform::Identity) * Local * Pose[Parent];
			Moved[Bone] = true;
		}
	}

	/** Component-space bones the engine hands out read-only. Changing them right after the animation finishes still draws this frame */
	TArray<FTransform>& EditablePose(USkeletalMeshComponent* Mesh)
	{
		return const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms());
	}
}

void PlayerBodyPose::ApplyArm(USkeletalMeshComponent* Mesh, const FQuat& Look, const FArmSettings& Settings, float Alpha)
{
	if (!Mesh || Alpha <= KINDA_SMALL_NUMBER || !Mesh->GetSkeletalMeshAsset()) return;
	const TCHAR* Side = Settings.bLeft ? TEXT("l") : TEXT("r");
	const int32 Upper = Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("upperarm_%s"), Side)));
	const int32 Lower = Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("lowerarm_%s"), Side)));
	const int32 Hand = Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("hand_%s"), Side)));
	const int32 Head = Mesh->GetBoneIndex(HeadBone);
	TArray<FTransform>& Pose = EditablePose(Mesh);
	if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Lower) || !Pose.IsValidIndex(Hand) || !Pose.IsValidIndex(Head)) return;

	// 눈(카메라) 기준으로 바라보는 방향 쪽에 손을 두고, 팔꿈치는 바깥 아래로 굽힙니다.
	// 머리뼈는 아래를 볼 때 애니메이션에서 기울어지므로, 머리뼈 기준이면 화면 속 손이 밀려납니다.
	const FVector HeadLocation = Pose[Head].TransformPosition(Settings.EyeOffset);
	FTransform UpperTo = Pose[Upper], LowerTo = Pose[Lower], HandTo = Pose[Hand];
	AnimationCore::SolveTwoBoneIK(UpperTo, LowerTo, HandTo,
		HeadLocation + Look.RotateVector(Settings.ElbowHint), HeadLocation + Look.RotateVector(Settings.HandOffset), Settings.MaxStretch > 1.0f, 1.0, Settings.MaxStretch);
	HandTo.SetRotation(Look * Settings.HandRotation);

	auto Blend = [Alpha](const FTransform& From, const FTransform& To)
	{
		FTransform Result;
		Result.Blend(From, To, Alpha);
		return Result;
	};
	// 손가락은 매 프레임 기준 자세에서 시작해 손바닥 쪽으로 말아 쥡니다. 각 마디의 Z축을 기준으로 굽힙니다.
	TArray<int32> Fingers, Thumbs;
	FindFingers(Mesh, Settings.bLeft, Fingers, Thumbs);
	TMap<int32, FQuat> Curls;
	const FQuat FingerCurl(FVector::UpVector, -FMath::DegreesToRadians(Settings.FingerCurl * Alpha));
	const FQuat ThumbCurl(FVector::UpVector, -FMath::DegreesToRadians(Settings.ThumbCurl * Alpha));
	for (const int32 Bone : Fingers) if (Bone != INDEX_NONE) Curls.Add(Bone, FingerCurl);
	for (const int32 Bone : Thumbs) if (Bone != INDEX_NONE) Curls.Add(Bone, ThumbCurl);
	// 엄지 뿌리를 돌려 긴 물건을 따라 눕지 않고 가로질러 감싸게 합니다.
	const int32 ThumbRoot = Mesh->GetBoneIndex(FName(*FString::Printf(TEXT("thumb_01_%s"), Side)));
	if (ThumbRoot != INDEX_NONE && !Settings.ThumbRootRotation.IsIdentity())
		Curls.Add(ThumbRoot, FQuat::Slerp(FQuat::Identity, Settings.ThumbRootRotation, Alpha));
	// 잡는 동작에서 가져온 손가락 모양이 있으면 그대로 씁니다. 기준 자세에서 그 모양까지의 회전을 각 마디에 줍니다.
	if (Settings.FingerPose)
	{
		Curls.Reset();
		const TArray<FTransform>& RefPose = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
		for (const TPair<FName, FQuat>& Joint : *Settings.FingerPose)
		{
			const int32 Bone = Mesh->GetBoneIndex(Joint.Key);
			if (!RefPose.IsValidIndex(Bone)) continue;
			Curls.Add(Bone, FQuat::Slerp(FQuat::Identity, RefPose[Bone].GetRotation().Inverse() * Joint.Value, Alpha));
		}
	}
	// 반쯤 들었을 때 손가락이 튀지 않도록, 들고 있는 정도가 낮으면 손가락은 애니메이션을 그대로 따릅니다.
	Propagate(Mesh, Pose, { { Upper, Blend(Pose[Upper], UpperTo) }, { Lower, Blend(Pose[Lower], LowerTo) }, { Hand, Blend(Pose[Hand], HandTo) } },
		Curls, Alpha >= 0.5f ? Hand : INDEX_NONE);
}

void PlayerBodyPose::BendSpine(USkeletalMeshComponent* Mesh, const FQuat& Turn, const TArray<FName>& SpineBones)
{
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || SpineBones.Num() == 0) return;
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FTransform>& Pose = EditablePose(Mesh);
	const FQuat Step = FQuat::Slerp(FQuat::Identity, Turn, 1.0f / SpineBones.Num());
	// 허리뼈마다 조금씩 돌리고, 그 아래 뼈(가슴, 머리, 팔)는 같이 따라 돌립니다.
	for (const FName& Name : SpineBones)
	{
		const int32 Root = Mesh->GetBoneIndex(Name);
		if (!Pose.IsValidIndex(Root)) continue;
		const FVector Pivot = Pose[Root].GetLocation();
		TBitArray<> Below(false, Pose.Num());
		Below[Root] = true;
		for (int32 Bone = Root; Bone < Pose.Num() && Bone < Skeleton.GetNum(); ++Bone)
		{
			const int32 Parent = Skeleton.GetParentIndex(Bone);
			if (Bone != Root && !(Parent != INDEX_NONE && Below[Parent])) continue;
			Below[Bone] = true;
			Pose[Bone].SetLocation(Pivot + Step.RotateVector(Pose[Bone].GetLocation() - Pivot));
			Pose[Bone].SetRotation(Step * Pose[Bone].GetRotation());
		}
	}
}

void PlayerBodyPose::KeepChestForward(USkeletalMeshComponent* Mesh, FName ChestBone, const TArray<FName>& SpineBones)
{
	if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return;
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform>& RefPose = Skeleton.GetRefBonePose();
	const int32 Chest = Mesh->GetBoneIndex(ChestBone);
	const TArray<FTransform>& Pose = Mesh->GetComponentSpaceTransforms();
	if (!Pose.IsValidIndex(Chest)) return;
	// 기준 자세의 가슴 방향과 지금 가슴 방향을 비교해, 위축(Z) 둘레로 돌아간 만큼만 되돌립니다.
	FTransform RefChest = FTransform::Identity;
	for (int32 Bone = Chest; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) RefChest = RefChest * RefPose[Bone];
	const FQuat Delta = Pose[Chest].GetRotation() * RefChest.GetRotation().Inverse();
	FQuat Swing, Twist;
	Delta.ToSwingTwist(FVector::UpVector, Swing, Twist);
	BendSpine(Mesh, Twist.Inverse(), SpineBones);
}
