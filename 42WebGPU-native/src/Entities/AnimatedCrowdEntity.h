#include <string>
#include <cmath>
#include <Navigation/CrowdAgent.h>
#include "AnimatedEntity.h"

class AnimatedCrowdEntity : public AnimatedEntity, public ICrowdAgentListener {

public:

	AnimatedCrowdEntity(const AnimatedModel& model, CrowdAgent* agent);
	~AnimatedCrowdEntity() override;

	void setIdleAnimation(const std::string& idleAnim);
	void setMoveAnimation(const std::string& moveAnim);
	void setAnimationNames(const std::string& idleAnim, const std::string& moveAnim);
	void setBlendTime(float blendTime);
	void setRotationOffsetYaw(float degrees);

	CrowdAgent* getCrowdAgent() const { return m_agent; }
	void onAgentTransformUpdated(CrowdAgent& agent, const NavVec3& position, const NavVec3& velocity) override;
	void onAgentStateChanged(CrowdAgent& agent, AgentMoveState oldState, AgentMoveState newState) override;
	void onAgentAddedToCrowd(CrowdAgent& agent, const NavVec3& spawnPosition) override;

private:

	CrowdAgent* m_agent = nullptr;
	std::string m_idleAnim;
	std::string m_moveAnim;
	float m_blendTime = 0.2f;
	float m_yawOffsetDeg = 0.0f;
	float m_currentYawDeg = 0.0f;
};