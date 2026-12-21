#include "../octree/Octree.h"
#include "../animation/AnimationState.h"
#include "AnimationNode.h"

bool AnimationNode::CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs) {
	return lhs->getBlendLayer() < rhs->getBlendLayer();
}

AnimationNode::AnimationNode(const AnimatedModel& animatedModel) :
	OctreeNode(),
	Animatable(),
	animatedModel(animatedModel),
	boneDescriptions(static_cast<AnimatedMesh*>(animatedModel.getMeshes().front())->getBoneDescriptions()),
	m_animationOrderDirty(true),
	m_animationDirty(true),
	m_skinningDirty(true),
	m_bones(nullptr), 
	m_rootBone(nullptr),
	m_skinMatrices(nullptr),
	m_updateSilent(false),
	m_numBones(0u),
	m_boneBoundingBoxDirty(true) {
	createBones();
}

AnimationNode::~AnimationNode() {
	delete[] m_bones;
	delete[] m_skinMatrices;
}

void AnimationNode::OnOctreeSet(Octree* octree) {
	OctreeNode::OnOctreeSet(octree);
	for (size_t i = 0; i < m_numBones; ++i) {
		m_skinMatrices[i] = m_bones[i]->getWorldTransformation() * boneDescriptions[i].offsetMatrix;
	}
	m_skinningDirty = true;
}

void AnimationNode::OnBoundingBoxChanged() {
	OctreeNode::OnBoundingBoxChanged();
	m_boneBoundingBoxDirty = true;
	m_worldBoundingBoxDirty = true;
}

void AnimationNode::OnTransformChanged() {
	OctreeNode::OnTransformChanged();
	m_skinningDirty = true;
	m_boneBoundingBoxDirty = true;
}

void AnimationNode::OnAnimationOrderChanged() {
	m_animationOrderDirty = true;
}

void AnimationNode::updateWorldBoundingBox() const {
	if (boneDescriptions.size()) {
		if (m_boneBoundingBoxDirty) {
			BoundingBox tempBox;
		
			for (size_t i = 0; i < boneDescriptions.size(); ++i) {
				if (boneDescriptions[i].active)
					tempBox.merge(boneDescriptions[i].boundingBox.transformed(m_bones[i]->getWorldTransformation()));
			}

			m_worldBoundingBox = tempBox;
			m_boneBoundingBox = tempBox.transformed(Matrix4f::Inverse(getWorldTransformation()));
			m_boneBoundingBoxDirty = false;

		}else {
			m_worldBoundingBox = m_boneBoundingBox.transformed(getWorldTransformation());
		}
	}else {
		m_worldBoundingBox = getLocalBoundingBox().transformed(getWorldTransformation());
	}
}

const BoundingBox& AnimationNode::getWorldBoundingBox() const {
	if (m_worldBoundingBoxDirty) {
		updateWorldBoundingBox();
		m_worldBoundingBoxDirty = false;
	}
	return m_worldBoundingBox;
}

const BoundingBox& AnimationNode::getLocalBoundingBox() const {
	return animatedModel.getBoundingBox();
}

void AnimationNode::OnAnimationUpdate(const float dt) {

}

void AnimationNode::cleanup() {
	if (m_bones) {
		for (size_t i = 0; i < m_numBones; ++i) {
			delete m_bones[i];
		}
		delete[] m_bones;
		m_bones = nullptr;
	}

	if (m_skinMatrices) {
		delete[] m_skinMatrices;
		m_skinMatrices = nullptr;
	}
	m_rootBone = nullptr;
}

void AnimationNode::createBones() {
	cleanup();
	m_numBones = static_cast<unsigned short>(boneDescriptions.size());
	m_skinMatrices = new Matrix4f[m_numBones];
	m_bones = new BoneNode*[m_numBones];

	for (size_t i = 0; i < m_numBones; ++i) {
		const BoneDescription& boneDescription = boneDescriptions[i];
		m_bones[i] = new BoneNode();
		m_bones[i]->setName(boneDescription.name);
		m_bones[i]->setPosition(boneDescription.initialPosition);
		m_bones[i]->setOrientation({ boneDescription.initialRotation[0], boneDescription.initialRotation[1], boneDescription.initialRotation[2], boneDescription.initialRotation[3] });
		m_bones[i]->setScale(boneDescription.initialScale);
		m_bones[i]->m_offsetMatrix = boneDescription.offsetMatrix;
	}

	for (size_t i = 0; i < m_numBones; ++i) {
		const BoneDescription& boneDescription = boneDescriptions[i];
		if (boneDescription.parentIndex == i) {
			m_bones[i]->setParent(this);
			m_rootBone = m_bones[i];
			m_bones[i]->setIsRootBone(true);
		}else if (boneDescription.parentIndex == -1) {
			m_bones[i]->setParent(m_bones[0]);
			m_bones[i]->setIsRootBone(false);
		}else {
			m_bones[i]->setParent(m_bones[boneDescription.parentIndex]);
		}
	}

	for (size_t i = 0u; i < m_numBones; ++i)
		m_bones[i]->countChildBones();
}

void AnimationNode::update(const float dt) {
	if ((m_frameNumber && wasInView(*m_frameNumber)) || m_updateSilent) {
		OnAnimationUpdate(dt);
		
		updateAnimation(dt);
		OnBoundingBoxChanged();
		updateSkinning();
	}
}

void AnimationNode::updateSkinning() {
	for (size_t i = 0; i < m_numBones; ++i) {
		m_skinMatrices[i] = m_bones[i]->getWorldTransformation() * boneDescriptions[i].offsetMatrix;
	}
	m_skinningDirty = false;
}

void AnimationNode::updateAnimation(float dt) {
	if (m_animationOrderDirty) {
		std::sort(m_animationStates.begin(), m_animationStates.end(), AnimationNode::CompareAnimationStates);
		m_animationOrderDirty = false;
	}
	
	for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
		AnimationState* state = (*it).get();

		if (state->isEnabled()) {
			if(!m_hasAnimationController)
				state->addTime(dt);
			state->apply();
		}
	}
	m_animationDirty = false;
}

AnimationState* AnimationNode::addAnimationState(const Animation& animation) {
	if (!m_numBones)
		return nullptr;

	AnimationState* existing = findAnimationState(animation);
	if (existing)
		return existing;

	m_animationStates.push_back(std::make_shared<AnimationState>(animation, m_rootBone));
	OnAnimationOrderChanged();
	return m_animationStates.back().get();
}

AnimationState* AnimationNode::addAnimationStateFront(const Animation& animation) {
	if (!m_numBones)
		return nullptr;

	AnimationState* existing = findAnimationState(animation);
	if (existing)
		return existing;

	m_animationStates.insert(m_animationStates.begin(), std::make_shared<AnimationState>(animation, m_rootBone));
	return m_animationStates.front().get();
}

AnimationState* AnimationNode::findAnimationState(const Animation& animation) const {
	for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
		if (&(*it)->getAnimation() == &animation)
			return (*it).get();
	}
	return nullptr;
}

AnimationState* AnimationNode::findAnimationState(const std::string& name) const {
	AnimationState* state = nullptr;
	for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
		const Animation& animation = (*it)->getAnimation();
		if (animation.m_animationName == name) {
			return (*it).get();
		}

	}
	return state;
}

void AnimationNode::removeAnimationState(const AnimationState* state) {
	for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
		if ((*it).get() == state) {
			m_animationStates.erase(it);
			OnAnimationOrderChanged();
			return;
		}
	}
}

const Matrix4f* AnimationNode::getSkinMatrices() const {
	return m_skinMatrices;
}

unsigned short AnimationNode::getNumBones() const {
	return m_numBones;
}

void AnimationNode::setUpdateSilent(bool updateSilent) {
	m_updateSilent = updateSilent;
}

BoneNode* AnimationNode::getRootBone() {
	return m_rootBone;
}