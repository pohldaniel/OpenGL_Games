#include <cstring>
#include <Recast.h>
#include <WebGPU/WgpDebugRenderer.h>
#include "CrowdAgent.h"
#include "CrowdManager.h"

static const float DEFAULT_AGENT_MAX_SPEED = 6.0f;
static const float DEFAULT_AGENT_MAX_ACCEL = 10.0f;
static const float DEFAULT_AGENT_RADIUS = 0.0f;
static const float DEFAULT_AGENT_HEIGHT = 0.0f;

CrowdArrivalParams CrowdAgent::DefaultArrivalParams;

CrowdAgent::CrowdAgent() :
	m_crowdManager(nullptr),
	m_agent(nullptr),
	m_listener(nullptr),
	m_agentCrowdId(-1),
	m_moveState(AgentMoveState::Idle),
	m_usingVelocityTarget(false),
	m_arrivalTimer(0.0f),
	m_updateNodePosition(true),
	m_maxAccel(DEFAULT_AGENT_MAX_ACCEL),
	m_maxSpeed(DEFAULT_AGENT_MAX_SPEED),
	m_radius(DEFAULT_AGENT_RADIUS),
	m_height(DEFAULT_AGENT_HEIGHT),
	m_queryFilterType(0),
	m_obstacleAvoidanceType(0),
	m_navQuality(NAVIGATIONQUALITY_HIGH),
	m_navPushiness(NAVIGATIONPUSHINESS_MEDIUM),
	m_separationWeight(2.0f),
	m_isEnabled(true) {
}

CrowdAgent::~CrowdAgent() {
	removeAgentFromCrowd();
}

void CrowdAgent::setMoveState(AgentMoveState newState) {
	if (m_moveState != newState) {
		const AgentMoveState oldState = m_moveState;
		m_moveState = newState;
		if (m_listener) {
			m_listener->onAgentStateChanged(*this, oldState, newState);
		}
	}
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
		params.separationWeight = m_separationWeight;
	}

	params.obstacleAvoidanceType = static_cast<unsigned char>(m_obstacleAvoidanceType);
	params.queryFilterType = static_cast<unsigned char>(m_queryFilterType);
	params.userData = this;

	m_agentCrowdId = m_crowdManager->getCrowd()->addAgent(&m_position.x, &params);
	if (m_agentCrowdId != -1) {
		m_agent = m_crowdManager->getCrowd()->getAgent(m_agentCrowdId);
		m_position = NavVec3(m_agent->npos);

		if (m_listener) {
			m_listener->onAgentAddedToCrowd(*this, m_position);
		}

		if (m_moveState == AgentMoveState::Moving) {
			if (m_usingVelocityTarget) {
				setTargetVelocity(m_targetVelocity);
			}
			else {
				setTargetPosition(m_targetPosition);
			}
		}
	}

	return m_agentCrowdId;
}

void CrowdAgent::removeAgentFromCrowd() {
	if (m_crowdManager && m_crowdManager->isInitialized() && m_agentCrowdId != -1) {
		if (m_agent) {
			m_position = NavVec3(m_agent->npos);
		}
		m_crowdManager->getCrowd()->removeAgent(m_agentCrowdId);
	}
	m_agentCrowdId = -1;
	m_agent = nullptr;
}

void CrowdAgent::OnCrowdUpdate(dtCrowdAgent* ag, float dt) {
	if (!ag) {
		return;
	}

	m_position = NavVec3(ag->npos);
	const NavVec3 vel(ag->vel);

	if (m_updateNodePosition && m_listener) {
		m_listener->onAgentTransformUpdated(*this, m_position, vel);
	}

	if (ag->state == DT_CROWDAGENT_STATE_OFFMESH) {
		setMoveState(AgentMoveState::OffMesh);
		return;
	}

	if (m_moveState == AgentMoveState::OffMesh && ag->state == DT_CROWDAGENT_STATE_WALKING) {
		setMoveState(AgentMoveState::Moving);
	}

	if (m_moveState == AgentMoveState::Moving && !m_usingVelocityTarget) {
		const float dx = m_targetPosition.x - ag->npos[0];
		const float dz = m_targetPosition.z - ag->npos[2];
		const float distSq = dx * dx + dz * dz;
		const float r = getRadius() > 0.0f ? getRadius() : 0.5f;

		const float goalRadius = r * m_arrivalParams.goalRadiusMultiplier;
		const float groupRadius = r * m_arrivalParams.groupRadiusMultiplier;

		// 1. Zielkern direkt erreicht
		if (distSq <= goalRadius * goalRadius) {
			m_crowdManager->getCrowd()->resetMoveTarget(m_agentCrowdId);
			setMoveState(AgentMoveState::Arrived);
		}
		// 2. Pfad aktiv, aber Agent wird im Gruppen-Pulk aufgehalten
		else if (ag->targetState == DT_CROWDAGENT_TARGET_VALID) {
			const float actualSpeedSq = ag->vel[0] * ag->vel[0] + ag->vel[2] * ag->vel[2];
			const float maxSpd = m_maxSpeed > 0.0f ? m_maxSpeed : 1.0f;
			const float minMoveSpeed = maxSpd * m_arrivalParams.stuckSpeedRatio;

			if (distSq <= groupRadius * groupRadius && actualSpeedSq < minMoveSpeed * minMoveSpeed) {
				m_arrivalTimer += dt;
				if (m_arrivalTimer >= m_arrivalParams.stuckTimeThreshold) {
					m_crowdManager->getCrowd()->resetMoveTarget(m_agentCrowdId);
					setMoveState(AgentMoveState::Arrived);
				}
			}
			else {
				m_arrivalTimer = 0.0f;
			}
		}
	}
}

void CrowdAgent::setPosition(const NavVec3& position) {
	m_position = position;
	if (isInCrowd()) {
		dtCrowdAgent* mutableAgent = m_crowdManager->getCrowd()->getEditableAgent(m_agentCrowdId);
		if (mutableAgent) {
			rcVcopy(mutableAgent->npos, &position.x);
		}
	}
}

void CrowdAgent::setTargetPosition(const NavVec3& position) {
	m_usingVelocityTarget = false;
	m_arrivalTimer = 0.0f;
	m_targetPosition = position;

	if (isInCrowd() && m_crowdManager) {
		dtPolyRef targetRef = 0;
		NavVec3 nearestPos = m_crowdManager->findNearestPoint(position, m_queryFilterType, &targetRef);
		if (targetRef) {
			m_targetPosition = nearestPos;
			m_crowdManager->getCrowd()->requestMoveTarget(m_agentCrowdId, targetRef, &nearestPos.x);
		}
	}

	setMoveState(AgentMoveState::Moving);
	if (m_listener) {
		m_listener->onAgentTargetChanged(*this, m_targetPosition);
	}
}

void CrowdAgent::setTargetVelocity(const NavVec3& velocity) {
	m_usingVelocityTarget = true;
	m_arrivalTimer = 0.0f;
	m_targetVelocity = velocity;

	if (isInCrowd() && m_crowdManager) {
		m_crowdManager->getCrowd()->requestMoveVelocity(m_agentCrowdId, &velocity.x);
	}

	setMoveState(AgentMoveState::Moving);
}

void CrowdAgent::stopMovement() {
	m_usingVelocityTarget = false;
	m_arrivalTimer = 0.0f;
	if (isInCrowd() && m_crowdManager) {
		m_crowdManager->getCrowd()->resetMoveTarget(m_agentCrowdId);
	}
	setMoveState(AgentMoveState::Idle);
}

void CrowdAgent::setListener(ICrowdAgentListener* listener) {
	m_listener = listener;
}

void CrowdAgent::setArrivalParams(const CrowdArrivalParams& params) {
	m_arrivalParams = params;
}

void CrowdAgent::setUpdateNodePosition(bool enable) {
	m_updateNodePosition = enable;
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

void CrowdAgent::setNavigationQuality(NavigationQuality quality) {
	m_navQuality = quality;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.updateFlags &= ~(DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO);
		if (m_navQuality > NAVIGATIONQUALITY_LOW) {
			params.updateFlags |= DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS;
			if (m_navQuality == NAVIGATIONQUALITY_HIGH) {
				params.updateFlags |= DT_CROWD_OPTIMIZE_TOPO;
			}
		}
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setNavigationPushiness(NavigationPushiness pushiness) {
	m_navPushiness = pushiness;
	switch (m_navPushiness) {
	case NAVIGATIONPUSHINESS_LOW:
		m_separationWeight = 4.0f;
		break;
	case NAVIGATIONPUSHINESS_MEDIUM:
		m_separationWeight = 2.0f;
		break;
	case NAVIGATIONPUSHINESS_HIGH:
		m_separationWeight = 0.5f;
		break;
	default:
		break;
	}

	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.updateFlags &= ~(DT_CROWD_SEPARATION | DT_CROWD_OBSTACLE_AVOIDANCE);
		if (m_navPushiness != NAVIGATIONPUSHINESS_NONE) {
			params.updateFlags |= DT_CROWD_SEPARATION | DT_CROWD_OBSTACLE_AVOIDANCE;
			params.separationWeight = m_separationWeight;
		}
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
	}
}

void CrowdAgent::setSeparationWeight(float weight) {
	m_separationWeight = weight;
	if (isInCrowd() && m_agent) {
		dtCrowdAgentParams params = m_agent->params;
		params.separationWeight = m_separationWeight;
		m_crowdManager->getCrowd()->updateAgentParameters(m_agentCrowdId, &params);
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
			setMoveState(AgentMoveState::Idle);
		}
	}
}

NavVec3 CrowdAgent::getPosition() const {
	return m_agent ? NavVec3(m_agent->npos) : m_position;
}
NavVec3 CrowdAgent::getDesiredVelocity() const {
	return m_agent ? NavVec3(m_agent->dvel) : NavVec3();
}
NavVec3 CrowdAgent::getActualVelocity() const {
	return m_agent ? NavVec3(m_agent->vel) : NavVec3();
}
void CrowdAgent::OnRenderDebug() {
	if (!m_isEnabled) {
		return;
	}
	const NavVec3 pos = getPosition();
	const float r = getRadius() > 0.0f ? getRadius() : 0.5f;
	const float h = getHeight() > 0.0f ? getHeight() : 2.0f;
	std::array<float, 4> agentColor = { 1.0f, 0.0f, 1.0f, 1.0f }; // Grün = Idle
	if (m_moveState == AgentMoveState::Moving || m_moveState == AgentMoveState::OffMesh) {
		agentColor = { 1.0f, 1.0f, 1.0f, 1.0f }; // Weiß = Läuft
	}
	else if (m_moveState == AgentMoveState::Arrived) {
		agentColor = { 1.0f, 0.8f, 0.0f, 1.0f }; // Orange = Angekommen
	}
	wgpDebugRendererAddCylinder(pos.toArray(), r, h, agentColor);
	if (isMoving() && !m_usingVelocityTarget) {
		wgpDebugRendererAddLine(pos.toArray(), m_targetPosition.toArray(), { 1.0f, 0.0f, 0.0f, 1.0f });
	}
}