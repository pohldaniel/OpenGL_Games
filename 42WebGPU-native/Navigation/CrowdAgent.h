#pragma once

#include <DetourCrowd.h>
#include "NavTypes.h"

class CrowdManager;
class CrowdAgent;

enum class AgentMoveState {
	Idle = 0,
	Moving,
	Arrived,
	OffMesh
};

enum NavigationQuality {
	NAVIGATIONQUALITY_LOW = 0,
	NAVIGATIONQUALITY_MEDIUM = 1,
	NAVIGATIONQUALITY_HIGH = 2
};

enum NavigationPushiness {
	NAVIGATIONPUSHINESS_LOW = 0,
	NAVIGATIONPUSHINESS_MEDIUM,
	NAVIGATIONPUSHINESS_HIGH,
	NAVIGATIONPUSHINESS_NONE
};

struct CrowdArrivalParams {
	static constexpr float DEFAULT_GOAL_RADIUS_MULTIPLIER = 1.5f;
	static constexpr float DEFAULT_GROUP_RADIUS_MULTIPLIER = 15.0f;
	static constexpr float DEFAULT_STUCK_SPEED_RATIO = 0.2f;
	static constexpr float DEFAULT_STUCK_TIME_THRESHOLD = 0.35f;

	float goalRadiusMultiplier = DEFAULT_GOAL_RADIUS_MULTIPLIER;
	float groupRadiusMultiplier = DEFAULT_GROUP_RADIUS_MULTIPLIER;
	float stuckSpeedRatio = DEFAULT_STUCK_SPEED_RATIO;
	float stuckTimeThreshold = DEFAULT_STUCK_TIME_THRESHOLD;
};

class ICrowdAgentListener {
public:
	virtual ~ICrowdAgentListener() = default;
	virtual void onAgentTransformUpdated(CrowdAgent& agent, const NavVec3& position, const NavVec3& velocity) {}
	virtual void onAgentStateChanged(CrowdAgent& agent, AgentMoveState oldState, AgentMoveState newState) {}
	virtual void onAgentTargetChanged(CrowdAgent& agent, const NavVec3& newTarget) {}
	virtual void onAgentAddedToCrowd(CrowdAgent& agent, const NavVec3& spawnPosition) {}
};

class CrowdAgent {

	friend class CrowdManager;

public:
	CrowdAgent();
	virtual ~CrowdAgent();

	void OnRenderDebug();

	// Bewegung & Ziele
	void setPosition(const NavVec3& position);
	void setTargetPosition(const NavVec3& position);
	void setTargetVelocity(const NavVec3& velocity);
	void stopMovement();

	// Konfiguration
	void setListener(ICrowdAgentListener* listener);
	void setArrivalParams(const CrowdArrivalParams& params);
	void setUpdateNodePosition(bool enable);
	void setMaxAccel(float maxAccel);
	void setMaxSpeed(float maxSpeed);
	void setRadius(float radius);
	void setHeight(float height);
	void setQueryFilterType(unsigned int queryFilterType);
	void setObstacleAvoidanceType(unsigned int obstacleAvoidanceType);
	void setNavigationQuality(NavigationQuality quality);
	void setNavigationPushiness(NavigationPushiness pushiness);
	void setSeparationWeight(float weight);
	void setIsEnabled(bool isEnabled);

	// Abfragen
	AgentMoveState getMoveState() const { return m_moveState; }
	bool isMoving() const { return m_moveState == AgentMoveState::Moving || m_moveState == AgentMoveState::OffMesh; }
	bool hasArrived() const { return m_moveState == AgentMoveState::Arrived; }
	bool isIdle() const { return m_moveState == AgentMoveState::Idle; }
	bool isInCrowd() const { return m_agentCrowdId != -1 && m_agent != nullptr; }
	bool isEnabled() const { return m_isEnabled; }
	bool isUsingVelocityTarget() const { return m_usingVelocityTarget; }

	NavVec3 getPosition() const;
	NavVec3 getDesiredVelocity() const;
	NavVec3 getActualVelocity() const;
	const NavVec3& getTargetPosition() const { return m_targetPosition; }
	const NavVec3& getTargetVelocity() const { return m_targetVelocity; }
	const CrowdArrivalParams& getArrivalParams() const { return m_arrivalParams; }

	int getAgentCrowdId() const { return m_agentCrowdId; }
	float getMaxAccel() const { return m_maxAccel; }
	float getMaxSpeed() const { return m_maxSpeed; }
	float getRadius() const { return m_radius; }
	float getHeight() const { return m_height; }
	unsigned int getQueryFilterType() const { return m_queryFilterType; }
	unsigned int getObstacleAvoidanceType() const { return m_obstacleAvoidanceType; }
	NavigationQuality getNavigationQuality() const { return m_navQuality; }
	NavigationPushiness getNavigationPushiness() const { return m_navPushiness; }
	float getSeparationWeight() const { return m_separationWeight; }

protected:
	virtual void OnCrowdUpdate(dtCrowdAgent* ag, float dt);
	int addAgentToCrowd();
	void removeAgentFromCrowd();
	void setMoveState(AgentMoveState newState);

	CrowdManager* m_crowdManager;
	const dtCrowdAgent* m_agent;
	ICrowdAgentListener* m_listener;

	int m_agentCrowdId;
	AgentMoveState m_moveState;
	bool m_usingVelocityTarget;

	NavVec3 m_position;
	NavVec3 m_targetPosition;
	NavVec3 m_targetVelocity;

	CrowdArrivalParams m_arrivalParams;
	float m_arrivalTimer;

	bool m_updateNodePosition;
	float m_maxAccel;
	float m_maxSpeed;
	float m_radius;
	float m_height;
	unsigned int m_queryFilterType;
	unsigned int m_obstacleAvoidanceType;
	NavigationQuality m_navQuality;
	NavigationPushiness m_navPushiness;
	float m_separationWeight;
	bool m_isEnabled;

	static CrowdArrivalParams DefaultArrivalParams;
};