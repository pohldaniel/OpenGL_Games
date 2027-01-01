#pragma once

#include <memory>
#include <numeric>
#include "BltContext.h"

#include "../engine/Camera.h"

class BltMousePickCallback : public btCollisionWorld::ClosestRayResultCallback {

public:

	btVector3 m_origin;
	btVector3 m_target;
	int m_userIndex;
	void* m_userPoiner;
	btCollisionObject* m_collisionObject;

	BltMousePickCallback(const btVector3& origin, const btVector3& target, int collisionFilterGroup = btBroadphaseProxy::DefaultFilter, int collisionFilterMask = btBroadphaseProxy::AllFilter) : btCollisionWorld::ClosestRayResultCallback(origin, target) {
		m_collisionFilterGroup = collisionFilterGroup;
		m_collisionFilterMask = collisionFilterMask;
		m_origin = origin;
		m_target = target;
		m_userIndex = -1;
		m_userPoiner = nullptr;
		m_collisionObject = nullptr;
	}

	btScalar addSingleResult(btCollisionWorld::LocalRayResult& rayResult, bool normalInWorldSpace) {
		return ClosestRayResultCallback::addSingleResult(rayResult, normalInWorldSpace);
	}
};

class  BltMousePickCallbackAll : public btCollisionWorld::AllHitsRayResultCallback {

public:

	btVector3 m_origin;
	btVector3 m_target;
	int index, m_userIndex1, m_userIndex2;
	void* m_userPointer1;
	void* m_userPointer2;
	btCollisionObject* m_collisionObject;

	BltMousePickCallbackAll(const btVector3& origin, const btVector3& target, int collisionFilterGroup = btBroadphaseProxy::DefaultFilter, int collisionFilterMask = btBroadphaseProxy::AllFilter) : btCollisionWorld::AllHitsRayResultCallback(origin, target) {
		m_collisionFilterGroup = collisionFilterGroup;
		m_collisionFilterMask = collisionFilterMask;
		m_origin = origin;
		m_target = target;
		index = -1;
		m_userIndex1 = -1;
		m_userIndex2 = -1;
		m_userPointer1 = nullptr;
		m_userPointer2 = nullptr;
		m_collisionObject = nullptr;
	}

	btScalar addSingleResult(btCollisionWorld::LocalRayResult& rayResult, bool normalInWorldSpace) {
		return AllHitsRayResultCallback::addSingleResult(rayResult, normalInWorldSpace);
	}
};


class  BltMousePicker {

public:

	BltMousePicker();
	~BltMousePicker();

	const bool click(unsigned int posX, unsigned int posY, const Camera& camera, btCollisionObject* collisonObject1 = nullptr, btCollisionObject* collisonObject2 = nullptr) const;
	const bool clickAll(unsigned int posX, unsigned int posY, const Camera& camera, const btCollisionObject* collisonObject = nullptr, const std::vector<btCollisionObject*>& collisonObjects = {}, int userIndex1 = -1) const;
	const bool clickOrthographic(unsigned int posX, unsigned int posY, const Camera& camera, btCollisionObject* collisonObject1 = nullptr, btCollisionObject* collisonObject2 = nullptr) const;
	const bool clickOrthographicAll(unsigned int posX, unsigned int posY, const Camera& camera, const btCollisionObject* collisonObject = nullptr, const std::vector<btCollisionObject*>& collisonObjects = {}, int userIndex1 = -1) const;
	void setHasPicked(bool value);

	void setIsActivated(bool isactivated);
	const BltMousePickCallback& getCallback() const;
	const BltMousePickCallbackAll& getCallbackAll() const;
	float getPickingDistance();

private:

	mutable BltMousePickCallback m_callback;
	mutable BltMousePickCallbackAll m_callbackAll;
	mutable float m_pickingDistance;

	bool m_hasPicked;
	bool m_isActivated;
};