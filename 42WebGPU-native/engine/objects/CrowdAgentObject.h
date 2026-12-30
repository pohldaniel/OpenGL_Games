#pragma once

#include "../Navigation/CrowdAgent.h"
#include "../BoundingBox.h"
#include "../Object.h"

class SceneNode;

class CrowdAgentObject : public Object {

public:

	CrowdAgentObject(const CrowdAgent& crowdAgent, SceneNode* controlledNode);

	virtual void OnPositionVelocityUpdate(const Vector3f& pos, const Vector3f& vel) = 0;
	virtual void OnInactive() = 0;
	virtual void OnTarget(const Vector3f& pos) = 0;
	virtual void OnAddAgent(const Vector3f& pos) = 0;

	void setControlledNode(SceneNode* controlledNode);
	void setPosition(const Vector3f& position) override;
	void setOrientation(const Vector3f& directionXZ) override;
	void setOrientation(const Quaternion& orientation) override;
	void translate(const Vector3f& trans) override;
	void translateRelative(const Vector3f& trans) override;

	const CrowdAgent& getCrowdAgent() const;
	
protected:

	SceneNode* m_controlledNode;

private:

	const CrowdAgent& crowdAgent;
};