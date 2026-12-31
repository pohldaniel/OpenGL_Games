#include <cstring>
#include <algorithm>
#include "CrowdManager.h"
#include "CrowdAgent.h"
#include "NavigationMesh.h"

static const unsigned int DEFAULT_MAX_AGENTS = 512;
static const float DEFAULT_MAX_AGENT_RADIUS = 0.0f;

CrowdManager::CrowdManager() :
	m_crowd(nullptr),
	m_navigationMesh(nullptr),
	m_maxAgents(DEFAULT_MAX_AGENTS),
	m_maxAgentRadius(DEFAULT_MAX_AGENT_RADIUS) {
}

CrowdManager::~CrowdManager() {
	for (CrowdAgent* a : m_ownedAgents) 
		delete a; 
	m_ownedAgents.clear();
	releaseCrowd();
}

bool CrowdManager::createCrowd() {
	releaseCrowd();

	if (!m_navigationMesh || !m_navigationMesh->isInitialized()) {
		return false;
	}

	m_crowd = dtAllocCrowd();
	if (!m_crowd) {
		return false;
	}

	const float maxRadius = m_maxAgentRadius > 0.0f ? m_maxAgentRadius : m_navigationMesh->getAgentRadius();
	if (!m_crowd->init(static_cast<int>(m_maxAgents), maxRadius, m_navigationMesh->m_navMesh)) {
		dtFreeCrowd(m_crowd);
		m_crowd = nullptr;
		return false;
	}

	// Bereits registrierte Agenten in die neu erstellte Crowd aufnehmen
	for (CrowdAgent* agent : m_agents) {
		if (agent && agent->isEnabled()) {
			agent->addAgentToCrowd();
		}
	}

	return true;
}

void CrowdManager::releaseCrowd() {
	for (CrowdAgent* agent : m_agents) {
		if (agent) {
			agent->m_agentCrowdId = -1;
			agent->m_agent = nullptr;
		}
	}

	if (m_crowd) {
		dtFreeCrowd(m_crowd);
		m_crowd = nullptr;
	}
}

void CrowdManager::update(float delta) {
	if (!m_crowd || !m_navigationMesh || !m_navigationMesh->isInitialized()) {
		return;
	}

	dtCrowdAgentDebugInfo debugInfo;
	std::memset(&debugInfo, 0, sizeof(debugInfo));
	m_crowd->update(delta, &debugInfo);

	for (CrowdAgent* agent : m_agents) {
		if (agent && agent->isInCrowd() && agent->m_agent) {
			dtCrowdAgent* mutableAgent = m_crowd->getEditableAgent(agent->m_agentCrowdId);
			if (mutableAgent) {
				agent->OnCrowdUpdate(mutableAgent, delta);
			}
		}
	}
}

void CrowdManager::OnRenderDebug() {
	for (CrowdAgent* agent : m_agents) {
		if (agent && agent->isEnabled()) {
			agent->OnRenderDebug();
		}
	}
}

void CrowdManager::addAgent(CrowdAgent* agent) {
	if (!agent) {
		return;
	}

	if (std::find(m_agents.begin(), m_agents.end(), agent) == m_agents.end()) {
		m_agents.push_back(agent);
	}

	agent->m_crowdManager = this;
	if (isInitialized() && agent->isEnabled()) {
		agent->setArrivalParams(CrowdAgent::DefaultArrivalParams);
		agent->addAgentToCrowd();
	}
}

CrowdAgent* CrowdManager::addAgent(const NavVec3& pos) {
	CrowdAgent* agent = new CrowdAgent();
	agent->setPosition(pos);
	m_ownedAgents.push_back(agent);
	addAgent(agent);
	return agent;
}

void CrowdManager::removeAgent(CrowdAgent* agent) {
	if (!agent) {
		return;
	}

	agent->removeAgentFromCrowd();
	agent->m_crowdManager = nullptr;

	auto it = std::find(m_agents.begin(), m_agents.end(), agent);
	if (it != m_agents.end()) {
		m_agents.erase(it);
	}
}

void CrowdManager::setCrowdTarget(const NavVec3& position) {
	for (CrowdAgent* agent : m_agents) {
		if (agent && agent->isEnabled()) {
			agent->setTargetPosition(position);
		}
	}
}

void CrowdManager::setMaxAgents(unsigned int maxAgents) {
	if (m_maxAgents != maxAgents && maxAgents > 0) {
		m_maxAgents = maxAgents;
		if (isInitialized()) {
			createCrowd();
		}
	}
}

void CrowdManager::setMaxAgentRadius(float maxAgentRadius) {
	if (m_maxAgentRadius != maxAgentRadius) {
		m_maxAgentRadius = maxAgentRadius;
		if (isInitialized()) {
			createCrowd();
		}
	}
}

void CrowdManager::setNavigationMesh(NavigationMesh* navMesh) {
	if (m_navigationMesh != navMesh) {
		m_navigationMesh = navMesh;
		createCrowd();
	}
}

float CrowdManager::getDefaultAgentRadius() const {
	return m_navigationMesh ? m_navigationMesh->getAgentRadius() : 0.6f;
}

float CrowdManager::getDefaultAgentHeight() const {
	return m_navigationMesh ? m_navigationMesh->getAgentHeight() : 2.0f;
}

void CrowdManager::setQueryFilterType(unsigned int queryFilterType) {
	// Reserviert für erweiterte Filter-Konfigurationen
}

void CrowdManager::setAreaCost(unsigned int queryFilterType, unsigned int areaID, float cost) {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE && areaID < DT_MAX_AREAS) {
		dtQueryFilter* filter = m_crowd->getEditableFilter(static_cast<int>(queryFilterType));
		if (filter) {
			filter->setAreaCost(static_cast<int>(areaID), cost);
		}
	}
}

float CrowdManager::getAreaCost(unsigned int queryFilterType, unsigned int areaID) const {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE && areaID < DT_MAX_AREAS) {
		const dtQueryFilter* filter = m_crowd->getFilter(static_cast<int>(queryFilterType));
		if (filter) {
			return filter->getAreaCost(static_cast<int>(areaID));
		}
	}
	return 1.0f;
}

void CrowdManager::setIncludeFlags(unsigned int queryFilterType, unsigned short flags) {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE) {
		dtQueryFilter* filter = m_crowd->getEditableFilter(static_cast<int>(queryFilterType));
		if (filter) {
			filter->setIncludeFlags(flags);
		}
	}
}

unsigned short CrowdManager::getIncludeFlags(unsigned int queryFilterType) const {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE) {
		const dtQueryFilter* filter = m_crowd->getFilter(static_cast<int>(queryFilterType));
		if (filter) {
			return filter->getIncludeFlags();
		}
	}
	return 0xffff;
}

void CrowdManager::setExcludeFlags(unsigned int queryFilterType, unsigned short flags) {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE) {
		dtQueryFilter* filter = m_crowd->getEditableFilter(static_cast<int>(queryFilterType));
		if (filter) {
			filter->setExcludeFlags(flags);
		}
	}
}

unsigned short CrowdManager::getExcludeFlags(unsigned int queryFilterType) const {
	if (m_crowd && queryFilterType < DT_CROWD_MAX_QUERY_FILTER_TYPE) {
		const dtQueryFilter* filter = m_crowd->getFilter(static_cast<int>(queryFilterType));
		if (filter) {
			return filter->getExcludeFlags();
		}
	}
	return 0;
}

void CrowdManager::setObstacleAvoidanceParams(unsigned int obstacleAvoidanceType, const CrowdObstacleAvoidanceParams& params) {
	if (m_crowd && obstacleAvoidanceType < DT_CROWD_MAX_OBSTAVOIDANCE_PARAMS) {
		dtObstacleAvoidanceParams dtParams;
		std::memcpy(&dtParams, &params, sizeof(dtParams));
		m_crowd->setObstacleAvoidanceParams(static_cast<int>(obstacleAvoidanceType), &dtParams);
	}
}

void CrowdManager::setDefaultArrivalParams(const CrowdArrivalParams& params) {
	CrowdAgent::DefaultArrivalParams = params;
}

CrowdObstacleAvoidanceParams CrowdManager::getObstacleAvoidanceParams(unsigned int obstacleAvoidanceType) const {
	CrowdObstacleAvoidanceParams params;
	std::memset(&params, 0, sizeof(params));
	if (m_crowd && obstacleAvoidanceType < DT_CROWD_MAX_OBSTAVOIDANCE_PARAMS) {
		const dtObstacleAvoidanceParams* dtParams = m_crowd->getObstacleAvoidanceParams(static_cast<int>(obstacleAvoidanceType));
		if (dtParams) {
			std::memcpy(&params, dtParams, sizeof(params));
		}
	}
	return params;
}

NavVec3 CrowdManager::findNearestPoint(const NavVec3& point, int queryFilterType, dtPolyRef* nearestRef) {
	if (!m_crowd || !m_navigationMesh) {
		return point;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->findNearestPoint(point, NavVec3(m_crowd->getQueryExtents()), filter, nearestRef);
}

NavVec3 CrowdManager::moveAlongSurface(const NavVec3& start, const NavVec3& end, int queryFilterType, int maxVisited) {
	if (!m_crowd || !m_navigationMesh) {
		return end;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->moveAlongSurface(start, end, NavVec3(m_crowd->getQueryExtents()), maxVisited, filter);
}

void CrowdManager::findPath(std::vector<NavVec3>& dest, const NavVec3& start, const NavVec3& end, int queryFilterType) {
	if (!m_crowd || !m_navigationMesh) {
		dest.clear();
		return;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	m_navigationMesh->findPath(dest, start, end, NavVec3(m_crowd->getQueryExtents()), filter);
}

NavVec3 CrowdManager::getRandomPoint(int queryFilterType, dtPolyRef* randomRef) {
	if (!m_crowd || !m_navigationMesh) {
		return NavVec3();
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->getRandomPoint(filter, randomRef);
}

NavVec3 CrowdManager::getRandomPointInCircle(const NavVec3& center, float radius, int queryFilterType, dtPolyRef* randomRef) {
	if (!m_crowd || !m_navigationMesh) {
		return center;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->getRandomPointInCircle(center, radius, NavVec3(m_crowd->getQueryExtents()), filter, randomRef);
}

float CrowdManager::getDistanceToWall(const NavVec3& point, float radius, int queryFilterType, NavVec3* hitPos, NavVec3* hitNormal) {
	if (!m_crowd || !m_navigationMesh) {
		return radius;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->getDistanceToWall(point, radius, NavVec3(m_crowd->getQueryExtents()), filter, hitPos, hitNormal);
}

NavVec3 CrowdManager::raycast(const NavVec3& start, const NavVec3& end, int queryFilterType, NavVec3* hitNormal) {
	if (!m_crowd || !m_navigationMesh) {
		return end;
	}
	const dtQueryFilter* filter = m_crowd->getFilter(queryFilterType);
	return m_navigationMesh->raycast(start, end, NavVec3(m_crowd->getQueryExtents()), filter, hitNormal);
}