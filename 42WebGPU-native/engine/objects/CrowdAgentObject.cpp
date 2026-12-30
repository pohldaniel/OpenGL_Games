#include "../scene/SceneNode.h"
#include "CrowdAgentObject.h"

CrowdAgentObject::CrowdAgentObject(const CrowdAgent& crowdAgent, SceneNode* controlledNode) : crowdAgent(crowdAgent), m_controlledNode(controlledNode){
	//crowdAgent.setOnPositionVelocityUpdate(std::bind(&CrowdAgentObject::OnPositionVelocityUpdate, this, std::placeholders::_1, std::placeholders::_2));
	//crowdAgent.setOnInactive(std::bind(&CrowdAgentObject::OnInactive, this));
	//crowdAgent.setOnTarget(std::bind(&CrowdAgentObject::OnTarget, this, std::placeholders::_1));
	//crowdAgent.setOnAddAgent(std::bind(&CrowdAgentObject::OnAddAgent, this, std::placeholders::_1));
	crowdAgent.setOnPositionVelocityUpdate([this](const NavVec3& pos, const NavVec3& vel) {
		OnPositionVelocityUpdate(Vector3f(pos.x, pos.y, pos.z), Vector3f(vel.x, vel.y, vel.z));
	});
	crowdAgent.setOnInactive([this]() {
		OnInactive();
	});
	crowdAgent.setOnTarget([this](const NavVec3& pos) {
		OnTarget(Vector3f(pos.x, pos.y, pos.z));
	});
	crowdAgent.setOnAddAgent([this](const NavVec3& pos) {
		OnAddAgent(Vector3f(pos.x, pos.y, pos.z));
	});
}

void CrowdAgentObject::setControlledNode(SceneNode* controlledNode) {
	m_controlledNode = controlledNode;
}

void CrowdAgentObject::setPosition(const Vector3f& position) {
	m_controlledNode->setPosition(position);
}

void CrowdAgentObject::setOrientation(const Vector3f& directionXZ) {
	m_controlledNode->getOrientation().set(directionXZ);
}

void CrowdAgentObject::setOrientation(const Quaternion& orientation) {
	m_controlledNode->setOrientation(orientation);
}

void CrowdAgentObject::translate(const Vector3f& trans) {
	m_controlledNode->translate(trans);
}

void CrowdAgentObject::translateRelative(const Vector3f& trans) {
	m_controlledNode->translateRelative(trans);
}

const CrowdAgent& CrowdAgentObject::getCrowdAgent() const {
	return crowdAgent;
}