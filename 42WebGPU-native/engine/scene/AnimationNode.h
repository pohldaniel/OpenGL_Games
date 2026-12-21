#pragma once
#include <memory>
#include "../animation/AnimatedModel.h"
#include "../animation/Bone.h"
#include "OctreeNode.h"
#include "BoneNode.h"

class AnimationState;
class AnimationNode : public OctreeNode, public Animatable {

	friend class AnimationController;

public:

	AnimationNode(const AnimatedModel& animatedModel);
	~AnimationNode();

	void OnOctreeSet(Octree* octree) override;
	void update(const float dt);

	AnimationState* addAnimationState(const Animation& animation) override;
	AnimationState* addAnimationStateFront(const Animation& animation) override;
	AnimationState* findAnimationState(const Animation& animation) const;
	AnimationState* findAnimationState(const std::string& name) const override;
	void removeAnimationState(const AnimationState* state) override;
	const Matrix4f* getSkinMatrices() const;
	unsigned short getNumBones() const;
	void setUpdateSilent(bool updateSilent);
	BoneNode* getRootBone();

protected:

	const BoundingBox& getWorldBoundingBox() const override;
	const BoundingBox& getLocalBoundingBox() const override;
	virtual void OnAnimationUpdate(const float dt);
	bool m_updateSilent;

private:

	void OnTransformChanged() override;
	void OnBoundingBoxChanged() override;
	void OnAnimationOrderChanged();
	void updateWorldBoundingBox() const;

	void updateAnimation(float dt);
	void updateSkinning();
	void createBones();
	void cleanup();

	mutable BoundingBox m_boneBoundingBox;
	mutable bool m_boneBoundingBoxDirty;

	mutable bool m_animationDirty;
	mutable bool m_skinningDirty;
	bool m_animationOrderDirty;
	unsigned short m_numBones;
	
	BoneNode* m_rootBone;
	BoneNode** m_bones;
	Matrix4f* m_skinMatrices;
	std::vector<std::shared_ptr<AnimationState>> m_animationStates;

	const AnimatedModel& animatedModel;
	const std::vector<BoneDescription>& boneDescriptions;

	static bool CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs);
};