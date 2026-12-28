#include "../octree/Octree.h"
#include "../animation/AnimationState.h"
#include "AnimationNode.h"

AnimationNode::AnimationNode(const AnimatedModel& animatedModel) :
	OctreeNode(),
	Animatable(),
	animatedModel(animatedModel),
	boneDescriptions(static_cast<AnimatedMesh*>(animatedModel.getMeshes().front())->getBoneDescriptions()),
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

void AnimationNode::updateWorldBoundingBox() const {
	if (!boneDescriptions.empty()) {
		BoundingBox worldBox;

		for (size_t i = 0; i < boneDescriptions.size(); ++i) {
			if (boneDescriptions[i].active) {
				worldBox.merge(boneDescriptions[i].boundingBox.transformed(m_bones[i]->getWorldTransformation()));
			}
		}

		m_worldBoundingBox = worldBox;
		m_boneBoundingBoxDirty = false;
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
			Animatable::setRootBone(m_rootBone);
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
		updateAnimations(dt);	
		updateSkinning();
		OnBoundingBoxChanged();
	}
}

void AnimationNode::updateSkinning() {
	for (size_t i = 0; i < m_numBones; ++i) {
		m_skinMatrices[i] = m_bones[i]->getWorldTransformation() * boneDescriptions[i].offsetMatrix;
	}
	m_skinningDirty = false;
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