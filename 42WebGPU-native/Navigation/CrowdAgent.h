#pragma once
#include <functional>
#include <DetourCrowd.h>
#include "NavTypes.h"

class CrowdManager;

enum CrowdAgentRequestedTarget {
	CA_REQUESTEDTARGET_NONE = 0,
	CA_REQUESTEDTARGET_POSITION,
	CA_REQUESTEDTARGET_VELOCITY
};

enum CrowdAgentTargetState {
	CA_TARGET_NONE = 0,
	CA_TARGET_FAILED,
	CA_TARGET_VALID,
	CA_TARGET_REQUESTING,
	CA_TARGET_WAITING_FOR_QUEUE,
	CA_TARGET_WAITING_FOR_PATH,
	CA_TARGET_VELOCITY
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

enum CrowdAgentState : int;

struct CrowdArrivalParams {
	static constexpr float DEFAULT_GOAL_RADIUS_MULTIPLIER = 1.5f;
	static constexpr float DEFAULT_GROUP_RADIUS_MULTIPLIER = 15.0f;
	static constexpr float DEFAULT_STUCK_SPEED_RATIO = 0.2f;
	static constexpr float DEFAULT_STUCK_TIME_THRESHOLD = 0.35f;

	float goalRadiusMultiplier = DEFAULT_GOAL_RADIUS_MULTIPLIER;   // Direkter Ankunftsradius (Faktor * Agenten-Radius)
	float groupRadiusMultiplier = DEFAULT_GROUP_RADIUS_MULTIPLIER; // Schwarm-Radius für wartende Gruppen (Faktor * Agenten-Radius)
	float stuckSpeedRatio = DEFAULT_STUCK_SPEED_RATIO;             // Ab wie viel % der MaxSpeed der Agent als "blockiert" gilt
	float stuckTimeThreshold = DEFAULT_STUCK_TIME_THRESHOLD;       // Wartezeit in Sekunden im Pulk bis zum Anhalten
};

class CrowdAgent {

	friend class CrowdManager;
	friend void CrowdAgentUpdateCallback(dtCrowdAgent* ag, float dt);

public:

	using PositionVelocityCallback = std::function<void(const NavVec3&, const NavVec3&)>;
	using SimpleCallback = std::function<void()>;
	using PositionCallback = std::function<void(const NavVec3&)>;

	CrowdAgent();
	virtual ~CrowdAgent();

	void OnRenderDebug();

	void setPosition(const NavVec3& position);
	void setTargetPosition(const NavVec3& position);
	void setTargetVelocity(const NavVec3& velocity);
	void resetTarget();

	void setUpdateNodePosition(bool unp);
	void setMaxAccel(float maxAccel);
	void setMaxSpeed(float maxSpeed);
	void setRadius(float radius);
	void setHeight(float height);
	void setQueryFilterType(unsigned int queryFilterType);
	void setObstacleAvoidanceType(unsigned int obstacleAvoidanceType);
	void setNavigationQuality(NavigationQuality val);
	void setNavigationPushiness(NavigationPushiness val);
	void setIsEnabled(bool isEnabled);
	void setArrivalParams(const CrowdArrivalParams& params);
	
	NavVec3 getPosition() const;
	NavVec3 getDesiredVelocity() const;
	NavVec3 getActualVelocity() const;
	const NavVec3& getTargetPosition() const;
	const NavVec3& getTargetVelocity() const;
	CrowdAgentRequestedTarget getRequestedTargetType() const;
	CrowdAgentTargetState getTargetState() const;
	CrowdAgentState getAgentState() const;
	const CrowdArrivalParams& getArrivalParams() const;

	bool getUpdateNodePosition() const;
	int getAgentCrowdId() const;
	float getMaxAccel() const;
	float getMaxSpeed() const;
	float getRadius() const;
	float getHeight() const;
	unsigned int getQueryFilterType() const;
	unsigned int getObstacleAvoidanceType() const;
	NavigationQuality getNavigationQuality() const;
	NavigationPushiness getNavigationPushiness() const;
	bool hasRequestedTarget() const;
	bool hasArrived() const;
	bool isInCrowd() const;
	bool isEnabled() const;

	void setSeparationWeight(float weight);
	float getSeparationWeight() const;
	void initCallbacks();

	void setOnPositionVelocityUpdate(PositionVelocityCallback cb) const { m_onPositionVelocityUpdate = std::move(cb); }
	void setOnInactive(SimpleCallback cb) const { m_onInactive = std::move(cb); }
	void setOnTarget(PositionCallback cb) const { m_onTarget = std::move(cb); }
	void setOnAddAgent(PositionCallback cb) const { m_onAddAgent = std::move(cb); }

	void setForceArrived(bool forceArrived) const { m_forceArrived = forceArrived; }
	bool isForceArrived() const { return m_forceArrived; }
	void resetAgent() const;
	void removeAgentFromCrowd() const;

protected:

	virtual void OnCrowdUpdate(dtCrowdAgent* ag, float dt);
	int addAgentToCrowd();

	mutable CrowdManager* m_crowdManager;
	mutable const dtCrowdAgent* m_agent;
	mutable int m_agentCrowdId;

	NavVec3 m_position;
	NavVec3 m_targetPosition;
	NavVec3 m_targetVelocity;
	CrowdAgentRequestedTarget m_requestedTargetType;
	CrowdAgentTargetState m_previousTargetState;
	CrowdAgentState m_previousAgentState;
	CrowdArrivalParams m_arrivalParams;

	bool m_updateNodePosition;
	float m_maxAccel;
	float m_maxSpeed;
	float m_radius;
	float m_height;
	unsigned int m_queryFilterType;
	unsigned int m_obstacleAvoidanceType;
	NavigationQuality m_navQuality;
	NavigationPushiness m_navPushiness;
	bool m_ignoreTransformChanges;
	bool m_isEnabled;
	float m_separationWeight;
	float m_arrivalTimer;

	mutable PositionVelocityCallback m_onPositionVelocityUpdate;
	mutable SimpleCallback m_onInactive;
	mutable PositionCallback m_onTarget;
	mutable PositionCallback m_onAddAgent;
	mutable bool m_forceArrived = false;

	static CrowdArrivalParams DefaultArrivalParams;
};