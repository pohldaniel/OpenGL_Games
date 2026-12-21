#pragma once
#include <engine/scene/SceneNode.h>
#include "Spline.h"

class SplinePath : public SceneNode {


public:

	SplinePath();
	virtual ~SplinePath() { };

	void OnRenderDebug(const Vector4f& color = { 1.0f, 0.0f, 0.0f, 1.0f });
	virtual void ApplyAttributes();
	void AddControlPoint(SceneNode* point, unsigned index = UINT_MAX);
	void RemoveControlPoint(SceneNode* point);
	void ClearControlPoints();


	void SetInterpolationMode(InterpolationMode interpolationMode);
	void SetSpeed(float speed) { speed_ = speed; }
	void SetPosition(float factor);
	void SetControlledNode(SceneNode* controlled);


	InterpolationMode GetInterpolationMode() const { return spline_.GetInterpolationMode(); }
	float GetSpeed() const { return speed_; }


	float GetLength() const { return length_; }
	float GetTraveled() const { return traveled_; }


	Vector3f GetPosition() const { return GetPoint(traveled_); }
	SceneNode* GetControlledNode() const { return controlledNode_; }

	Vector3f GetPoint(float factor) const;

	void Move(float timeStep);
	void Reset();
	bool IsFinished() const { return traveled_ >= 1.0f; }
	void SetControlPointIdsAttr(const std::vector<unsigned int>& value);
	const std::vector<unsigned int>& GetControlPointIdsAttr() const { return controlPointIdsAttr_; }
	void SetControlledIdAttr(unsigned value);
	unsigned GetControlledIdAttr() const { return controlledIdAttr_; }

protected:

	void OnMarkedDirty(SceneNode* point);
	void OnNodeSetEnabled(SceneNode* point);

private:

	//void UpdateNodeIds();
	void CalculateLength();

	Spline spline_;
	float speed_;
	float elapsedTime_;
	float traveled_;
	float length_;
	bool dirty_;
	SceneNode* controlledNode_;
	std::vector<SceneNode*> controlPoints_;
	mutable std::vector<unsigned int> controlPointIdsAttr_;
	mutable unsigned controlledIdAttr_;
};