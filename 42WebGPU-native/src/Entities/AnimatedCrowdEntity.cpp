#include "AnimatedCrowdEntity.h"

AnimatedCrowdEntity::AnimatedCrowdEntity(const AnimatedModel& model, CrowdAgent* agent) :
	AnimatedEntity(model),
	m_agent(agent){

	if (m_agent) {
		m_agent->setListener(this);
		const NavVec3 pos = m_agent->getPosition();
		setPosition(pos.x, pos.y, pos.z);
	}

	if (m_animationController && !m_idleAnim.empty()) {
		m_animationController->playExclusive(m_idleAnim, 0, true, 0.0f);
	}
}

AnimatedCrowdEntity::~AnimatedCrowdEntity() {
	if (m_agent) {
		m_agent->setListener(nullptr);
	}
}

void AnimatedCrowdEntity::setIdleAnimation(const std::string& idleAnim) {
	m_idleAnim = idleAnim;
}

void AnimatedCrowdEntity::setMoveAnimation(const std::string& moveAnim) {
	m_moveAnim = moveAnim;
}

void AnimatedCrowdEntity::setAnimationNames(const std::string& idleAnim, const std::string& moveAnim) {
	setIdleAnimation(idleAnim);
	setMoveAnimation(moveAnim);
}

void AnimatedCrowdEntity::setBlendTime(float blendTime) {
	m_blendTime = blendTime;
}

void AnimatedCrowdEntity::setRotationOffsetYaw(float degrees) {
	m_yawOffsetDeg = degrees;
}

void AnimatedCrowdEntity::onAgentAddedToCrowd(CrowdAgent& agent, const NavVec3& spawnPosition) {
	setPosition(spawnPosition.x, spawnPosition.y, spawnPosition.z);
}

void AnimatedCrowdEntity::onAgentTransformUpdated(CrowdAgent& agent, const NavVec3& position, const NavVec3& velocity) {
	setPosition(position.x, position.y, position.z);
	const float speedSq = velocity.x * velocity.x + velocity.z * velocity.z;
	if (speedSq > 0.05f) {
		const float targetYawDeg = std::atan2(velocity.x, velocity.z) * _180_ON_PI + m_yawOffsetDeg;
		float diff = targetYawDeg - m_currentYawDeg;
		while (diff > 180.0f) diff -= 360.0f;
		while (diff < -180.0f) diff += 360.0f;

		m_currentYawDeg += diff * 0.2f;
		setOrientation(0.0f, m_currentYawDeg, 0.0f);
	}
}

void AnimatedCrowdEntity::onAgentStateChanged(CrowdAgent& agent, AgentMoveState oldState, AgentMoveState newState) {
	if (!m_animationController) {
		return;
	}

	if (newState == AgentMoveState::Moving || newState == AgentMoveState::OffMesh) {
		if (!m_moveAnim.empty()) {
			m_animationController->fadeAndPlay(m_moveAnim, m_blendTime);
		}
	}
	else if (newState == AgentMoveState::Idle || newState == AgentMoveState::Arrived) {
		if (!m_idleAnim.empty()) {
			m_animationController->fadeAndPlay(m_idleAnim, m_blendTime);
		}
	}
}