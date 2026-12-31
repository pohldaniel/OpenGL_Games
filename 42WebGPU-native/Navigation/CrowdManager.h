#pragma once

#include <vector>
#include <DetourCrowd.h>
#include "NavTypes.h"

class NavigationMesh;
class CrowdAgent;

struct CrowdObstacleAvoidanceParams {
	float velBias;
	float weightDesVel;
	float weightCurVel;
	float weightSide;
	float weightToi;
	float horizTime;
	unsigned char gridSize;
	unsigned char adaptiveDivs;
	unsigned char adaptiveRings;
	unsigned char adaptiveDepth;
};

struct CrowdArrivalParams;

class CrowdManager {

	friend class CrowdAgent;

public:
	CrowdManager();
	virtual ~CrowdManager();

	void update(float delta);
	void OnRenderDebug();

	bool createCrowd();
	void releaseCrowd();

	void setMaxAgents(unsigned int maxAgents);
	void setMaxAgentRadius(float maxAgentRadius);
	void setNavigationMesh(NavigationMesh* navMesh);
	void setQueryFilterType(unsigned int queryFilterType);
	void setAreaCost(unsigned int queryFilterType, unsigned int areaID, float cost);
	void setIncludeFlags(unsigned int queryFilterType, unsigned short flags);
	void setExcludeFlags(unsigned int queryFilterType, unsigned short flags);
	void setObstacleAvoidanceParams(unsigned int obstacleAvoidanceType, const CrowdObstacleAvoidanceParams& params);
	void setDefaultArrivalParams(const CrowdArrivalParams& params);

	NavVec3 findNearestPoint(const NavVec3& point, int queryFilterType, dtPolyRef* nearestRef = nullptr);
	NavVec3 moveAlongSurface(const NavVec3& start, const NavVec3& end, int queryFilterType, int maxVisited = 3);
	void findPath(std::vector<NavVec3>& dest, const NavVec3& start, const NavVec3& end, int queryFilterType);
	NavVec3 getRandomPoint(int queryFilterType, dtPolyRef* randomRef = nullptr);
	NavVec3 getRandomPointInCircle(const NavVec3& center, float radius, int queryFilterType, dtPolyRef* randomRef = nullptr);
	float getDistanceToWall(const NavVec3& point, float radius, int queryFilterType, NavVec3* hitPos = nullptr, NavVec3* hitNormal = nullptr);
	NavVec3 raycast(const NavVec3& start, const NavVec3& end, int queryFilterType, NavVec3* hitNormal = nullptr);

	unsigned int getMaxAgents() const { return m_maxAgents; }
	float getMaxAgentRadius() const { return m_maxAgentRadius; }
	float getDefaultAgentRadius() const;
	float getDefaultAgentHeight() const;
	NavigationMesh* getNavigationMesh() const { return m_navigationMesh; }
	unsigned int getNumQueryFilterTypes() const { return DT_CROWD_MAX_QUERY_FILTER_TYPE; }
	unsigned int getNumObstacleAvoidanceTypes() const { return DT_CROWD_MAX_OBSTAVOIDANCE_PARAMS; }

	float getAreaCost(unsigned int queryFilterType, unsigned int areaID) const;
	unsigned short getIncludeFlags(unsigned int queryFilterType) const;
	unsigned short getExcludeFlags(unsigned int queryFilterType) const;
	CrowdObstacleAvoidanceParams getObstacleAvoidanceParams(unsigned int obstacleAvoidanceType) const;

	bool isInitialized() const { return m_crowd != nullptr; }
	dtCrowd* getCrowd() const { return m_crowd; }

	void addAgent(CrowdAgent* agent);
	CrowdAgent* addAgent(const NavVec3& pos);
	void removeAgent(CrowdAgent* agent);
	const std::vector<CrowdAgent*>& getAgents() const { return m_agents; }
	void setCrowdTarget(const NavVec3& position);

protected:

	dtCrowd* m_crowd;
	NavigationMesh* m_navigationMesh;
	unsigned int m_maxAgents;
	float m_maxAgentRadius;
	std::vector<CrowdAgent*> m_agents;
	std::vector<CrowdAgent*> m_ownedAgents;
};