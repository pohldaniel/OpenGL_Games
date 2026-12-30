#include <cstring>
#include <Recast.h>
#include <WebGPU/WgpDebugRenderer.h>
#include "CrowdAgent.h"
#include "CrowdManager.h"

static const float DEFAULT_AGENT_MAX_SPEED = 0.0f;
static const float DEFAULT_AGENT_MAX_ACCEL = 0.0f;
static const float DEFAULT_AGENT_RADIUS = 0.0f;
static const float DEFAULT_AGENT_HEIGHT = 0.0f;
static const float DEFAULT_AGENT_AVOIDANCE_WEIGHT = 0.5f;

void CrowdAgentUpdateCallback(dtCrowdAgent* ag, float dt) {
	static_cast<CrowdAgent*>(ag->params.userData)->OnCrowdUpdate(ag, dt);
}

CrowdAgent::CrowdAgent() :
	m_crowdManager(nullptr),
	m_agent(nullptr),
	m_agentCrowdId(-1),
	m_requestedTargetType(CA_REQUESTEDTARGET_NONE),
	m_previousTargetState(CA_TARGET_NONE),
	m_previousAgentState(DT_CROWDAGENT_STATE_INVALID),
	m_updateNodePosition(true),
	m_maxAccel(DEFAULT_AGENT_MAX_ACCEL),
	m_maxSpeed(DEFAULT_AGENT_MAX_SPEED),
	m_radius(DEFAULT_AGENT_RADIUS),
	m_height(DEFAULT_AGENT_HEIGHT),
	m_queryFilterType(0),
	m_obstacleAvoidanceType(0),
	m_navQuality(NAVIGATIONQUALITY_HIGH),
	m_navPushiness(NAVIGATIONPUSHINESS_MEDIUM),
	m_ignoreTransformChanges(false),
	m_isEnabled(true),
	m_separationWeight(2.0f) {
}

CrowdAgent::~CrowdAgent() {
	removeAgentFromCrowd();
}

void CrowdAgent::OnCrowdUpdate(dtCrowdAgent* ag, float dt) {
	if (!ag) {
		return;
	}

	const NavVec3 pos(ag->npos);
	const NavVec3 vel(ag->vel);

	if (m_updateNodePosition && m_onPositionVelocityUpdate) {
		m_onPositionVelocityUpdate(pos, vel);
	}

	const CrowdAgentState currentState = static_cast<CrowdAgentState>(ag->state);
	if (currentState == DT_CROWDAGENT_STATE_INVALID && m_previousAgentState != DT_CROWDAGENT_STATE_INVALID) {
		if (m_onInactive) {
			m_onInactive();
		}
	}
	m_previousAgentState = currentState;
}

int CrowdAgent::addAgentToCrowd() {
	if (!m_crowdManager || !m_crowdManager->isInitialized()) {
		return -1;
	}

	if (m_agentCrowdId != -1) {
		return m_agentCrowdId;
	}

	dtCrowdAgentParams params;
	std::memset(&params, 0, sizeof(params));
	params.radius = m_radius > 0.0f ? m_radius : m_crowdManager->getDefaultAgentRadius();
	params.height = m_height > 0.0f ? m_height : m_crowdManager->getDefaultAgentHeight();
	params.maxAcceleration = m_maxAccel;
	params.maxSpeed = m_maxSpeed;
	params.collisionQueryRange = params.radius * 12.0f;
	params.pathOptimizationRange = params.radius * 30.0f;
	params.updateFlags = 0;

	if (m_navQuality > NAVIGATIONQUALITY_LOW) {
		params.updateFlags |= DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS;
		if (m_navQuality == NAVIGATIONQUALITY_HIGH) {
			params.updateFlags |= DT_CROWD_OPTIMIZE_TOPO;
		}
	}

	if (m_navPushiness != NAVIGATIONPUSHINESS_NONE) {
		params.updateFlags |= DT_CROWD_SEPARATION | DT_CROWD_OBSTACLE_AVOIDANCE;
		switch (m_navPushiness) {
		case NAVIGATIONPUSHINESS_LOW:
			params.separationWeight = 4.0f;
			break;
		case NAVIGATIONPUSHINESS_MEDIUM:
			params.separationWeight = 2.0f;
			break;
		case NAVIGATIONPUSHINESS_HIGH:
			params.separationWeight = 0.5f;
			break;
		default:
			break;
		}
	}

	params.obstacleAvoidanceType = static_cast<unsigned char>(m_obstacleAvoidanceType);
	params.queryFilterType = static_cast<unsigned char>(m_queryFilterType);
	params.userData = this;

	m_agentCrowdId = m_crowdManager->getCrowd()->addAgent(&m_targetPosition.x, &params);
	if (m_agentCrowdId != -1) {
		m_agent = m_crowdManager->getCrowd()->getAgent(m_agentCrowdId);
		if (m_onAddAgent) {
			m_onAddAgent(NavVec3(m_agent->npos));
		}
		if (m_requestedTargetType == CA_REQUESTEDTARGET_POSITION) {
			setTargetPosition(m_targetPosition);
		}
		else if (m_requestedTargetType == CA_REQUESTEDTARGET_VELOCITY) {
			setTargetVelocity(m_targetVelocity);
		}
	}

	return m_agentCrowdId;
}

void CrowdAgent::resetAgent() const {
	m_forceArrived = false;
	if (isInCrowd() && m_crowdManager) {
		m_crowdManager->getCrowd()->resetMoveTarget(m_agentCrowdId);
	}
}

void CrowdAgent::removeAgentFromCrowd() const {
	if (m_crowdManager && m_crowdManager->isInitialized() && m_agentCrowdId != -1) {
		m_crowdManager->getCrowd()->removeAgent(m_agentCrowdId);
	}
	m_agentCrowdId = -1;
	m_agent = nullptr;
}

void CrowdAgent::setPosition(const NavVec3& position) {
	if (isInCrowd() && m_agent) {
		dtCrowdAgent* mutableAgent = m_crowdManager->getCrowd()->getEditableAgent(m_agentCrowdId);
		if (mutableAgent) {
			rcVcopy(mutableAgent->npos, &position.x);
		}
	}
	else {
		m_targetPosition = position;
	}
}

void CrowdAgent::setTargetPosition(const NavVec3& position) {
	m_targetPosition = position;
	m_requestedTargetType = CA_REQUESTEDTARGET_POSITION;

	if (isInCrowd() && m_crowdManager) {
		dtPolyRef targetRef = 0;
		NavVec3 nearestPos = m_crowdManager->findNearestPoint(position, m_queryFilterType, &targetRef);
		if (targetRef) {
			m_crowdManager->getCrowd()->requestMoveTarget(m_agentCrowdId, targetRef, &nearestPos.x);
			if (m_onTarget) {
				m_onTarget(nearestPos);
			}
		}
	}
}

void CrowdAgent::setTargetVelocity(const NavVec3& velocity) {
	m_targetVelocity = velocity;
	m_requestedTargetType = CA_REQUESTEDTARGET_VELOCITY;

	if (isInCrowd() && m_crowdManager) {
		m_crowdManager->getCrowd()->requestMoveVelocity(m_agentCrowdId, &velocity.x);
	}
}

void CrowdAgent::resetTarget() {
	m_requestedTargetType = CA_REQUESTEDTARGET_NONE;
	if (isInCrowd() && m_crowdManager) {
		m_crowdManager->getCrowd()->resetMoveTarget(m_agentCrowdId);
	}
}

void CrowdAgent::setUpdateNodePosition(bool unp) {
	m_updateNodePosition = unp;
}

void CrowdAgent::setMaxAccel(float maxAccel) {
	m_maxAccel = maxAccel;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.maxAcceleration = m_maxAccel;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setMaxSpeed(float maxSpeed) {
	m_maxSpeed = maxSpeed;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.maxSpeed = m_maxSpeed;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setRadius(float radius) {
	m_radius = radius;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.radius = m_radius;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setHeight(float height) {
	m_height = height;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.height = m_height;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setQueryFilterType(unsigned int queryFilterType) {
	m_queryFilterType = queryFilterType;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.queryFilterType = static_cast<unsigned char>(m_queryFilterType);
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setObstacleAvoidanceType(unsigned int obstacleAvoidanceType) {
	m_obstacleAvoidanceType = obstacleAvoidanceType;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.obstacleAvoidanceType = static_cast<unsigned char>(m_obstacleAvoidanceType);
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setNavigationQuality(NavigationQuality val) {
	m_navQuality = val;
	if (isInCrowd()) {
		removeAgentFromCrowd();
		addAgentToCrowd();
	}
}

void CrowdAgent::setNavigationPushiness(NavigationPushiness val) {
	m_navPushiness = val;
	if (isInCrowd()) {
		removeAgentFromCrowd();
		addAgentToCrowd();
	}
}

void CrowdAgent::setIsEnabled(bool isEnabled) {
	if (m_isEnabled != isEnabled) {
		m_isEnabled = isEnabled;
		if (m_isEnabled) {
			addAgentToCrowd();
		}
		else {
			removeAgentFromCrowd();
		}
	}
}

NavVec3 CrowdAgent::getPosition() const {
	return m_agent ? NavVec3(m_agent->npos) : m_targetPosition;
}

NavVec3 CrowdAgent::getDesiredVelocity() const {
	return m_agent ? NavVec3(m_agent->dvel) : NavVec3();
}

NavVec3 CrowdAgent::getActualVelocity() const {
	return m_agent ? NavVec3(m_agent->vel) : NavVec3();
}

const NavVec3& CrowdAgent::getTargetPosition() const {
	return m_targetPosition;
}

const NavVec3& CrowdAgent::getTargetVelocity() const {
	return m_targetVelocity;
}

CrowdAgentRequestedTarget CrowdAgent::getRequestedTargetType() const {
	return m_requestedTargetType;
}

CrowdAgentTargetState CrowdAgent::getTargetState() const {
	return m_agent ? static_cast<CrowdAgentTargetState>(m_agent->targetState) : CA_TARGET_NONE;
}

CrowdAgentState CrowdAgent::getAgentState() const {
	return m_agent ? static_cast<CrowdAgentState>(m_agent->state) : DT_CROWDAGENT_STATE_INVALID;
}

bool CrowdAgent::getUpdateNodePosition() const {
	return m_updateNodePosition;
}

int CrowdAgent::getAgentCrowdId() const {
	return m_agentCrowdId;
}

float CrowdAgent::getMaxAccel() const {
	return m_maxAccel;
}

float CrowdAgent::getMaxSpeed() const {
	return m_maxSpeed;
}

float CrowdAgent::getRadius() const {
	return m_radius;
}

float CrowdAgent::getHeight() const {
	return m_height;
}

unsigned int CrowdAgent::getQueryFilterType() const {
	return m_queryFilterType;
}

unsigned int CrowdAgent::getObstacleAvoidanceType() const {
	return m_obstacleAvoidanceType;
}

NavigationQuality CrowdAgent::getNavigationQuality() const {
	return m_navQuality;
}

NavigationPushiness CrowdAgent::getNavigationPushiness() const {
	return m_navPushiness;
}

bool CrowdAgent::hasRequestedTarget() const {
	return m_requestedTargetType != CA_REQUESTEDTARGET_NONE;
}

bool CrowdAgent::hasArrived() const {
	if (!isInCrowd() || !m_agent || m_requestedTargetType != CA_REQUESTEDTARGET_POSITION) {
		return false;
	}
	if (m_forceArrived) {
		return true;
	}
	const float dx = m_targetPosition.x - m_agent->npos[0];
	const float dz = m_targetPosition.z - m_agent->npos[2];
	const float radius = getRadius() > 0.0f ? getRadius() : 0.5f;
	return (dx * dx + dz * dz) <= (radius * radius);
}

bool CrowdAgent::isInCrowd() const {
	return m_agentCrowdId != -1 && m_agent != nullptr;
}

bool CrowdAgent::isEnabled() const {
	return m_isEnabled;
}

void CrowdAgent::setSeparationWeight(float weight) {
	m_separationWeight = weight;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.separationWeight = m_separationWeight;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

float CrowdAgent::getSeparationWeight() const {
	return m_separationWeight;
}

void CrowdAgent::initCallbacks() {
	// Optionaler Hook für eigene Ableitungen oder Callback-Initialisierung
}

void CrowdAgent::OnRenderDebug() {
	if (!m_isEnabled) {
		return;
	}

	const NavVec3 pos = getPosition();
	const float r = getRadius() > 0.0f ? getRadius() : 0.5f;
	const std::array<float, 4> agentColor = { 1.0f, 0.8f, 0.0f, 1.0f };
	const std::array<float, 4> velColor = { 1.0f, 0.0f, 0.0f, 1.0f };

	wgpDebugRendererAddSphere(pos.toArray(), r, agentColor);

	if (m_requestedTargetType == CA_REQUESTEDTARGET_POSITION) {
		wgpDebugRendererAddLine(pos.toArray(), m_targetPosition.toArray(), velColor);
	}
}