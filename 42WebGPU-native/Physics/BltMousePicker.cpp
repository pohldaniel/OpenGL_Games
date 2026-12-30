#include "BltContext.h"
#include "BltMousePicker.h"
#include "Application.h"

MousePicker::MousePicker() : 
	m_callback(btVector3(0.0f, 0.0f, 0.0f), btVector3(0.0f, 0.0f, 0.0f)), 
	m_callbackAll(btVector3(0.0f, 0.0f, 0.0f), btVector3(0.0f, 0.0f, 0.0f)), 
	m_hasPicked(false), 
    m_isActivated(false),
    m_pickingDistance(0.0f) {

	
}

MousePicker::~MousePicker() {
	
}

const bool MousePicker::click(unsigned int posX, unsigned int posY, const Camera& camera, btCollisionObject* collisonObject1, btCollisionObject* collisonObject2) const {
	float mouseXndc = (2.0f * posX) / static_cast<float>(Application::Width) - 1.0f;
	float mouseYndc = 1.0f - (2.0f * posY) / static_cast<float>(Application::Height);

	float tanfov = camera.getInvPerspectiveMatrixNew()[1][1];
	float aspect = (static_cast<float>(Application::Width) / static_cast<float>(Application::Height));

	Vector3f rayStartWorld = camera.getPosition() + (camera.getCamX() * mouseXndc * tanfov * aspect + camera.getCamY() * mouseYndc * tanfov + camera.getViewDirection()) * camera.getNear();
	Vector3f rayEndWorld = camera.getPosition() + (camera.getCamX() * mouseXndc * tanfov * aspect + camera.getCamY() * mouseYndc * tanfov + camera.getViewDirection()) * camera.getFar();

	m_callback = MousePickCallback(BltContext::VectorFrom(rayStartWorld), BltContext::VectorFrom(rayEndWorld), BltContext::MOUSEPICKER, BltContext::PICKABLE_OBJECT);
	bltContext.dynamicsWorld->rayTest(m_callback.m_origin, m_callback.m_target, m_callback);

	if (m_callback.hasHit() && m_callback.btCollisionWorld::RayResultCallback::m_collisionObject != collisonObject2) {
		m_pickingDistance = (m_callback.m_hitPointWorld - m_callback.m_origin).length();
		m_callback.m_collisionObject = const_cast<btCollisionObject*>(m_callback.btCollisionWorld::RayResultCallback::m_collisionObject);
		m_callback.m_userIndex = m_callback.m_collisionObject->getUserIndex();
		m_callback.m_userPoiner = m_callback.m_collisionObject->getUserPointer();
		return collisonObject1 == nullptr ? true : collisonObject1 == m_callback.m_collisionObject;
	}else {
		return false;
	}
}

const bool MousePicker::clickAll(unsigned int posX, unsigned int posY, const Camera& camera, const btCollisionObject* collisonObject, const std::vector<btCollisionObject*>& collisonObjects, int userIndex1) const {
	float mouseXndc = (2.0f * posX) / static_cast<float>(Application::Width) - 1.0f;
	float mouseYndc = 1.0f - (2.0f * posY) / static_cast<float>(Application::Height);

	float tanfov = camera.getInvPerspectiveMatrixNew()[1][1];
	float aspect = (static_cast<float>(Application::Width) / static_cast<float>(Application::Height));

	Vector3f rayStartWorld = camera.getPosition() + (camera.getCamX() * mouseXndc * tanfov * aspect + camera.getCamY() * mouseYndc * tanfov + camera.getViewDirection()) * camera.getNear();
	Vector3f rayEndWorld = camera.getPosition() + (camera.getCamX() * mouseXndc * tanfov * aspect + camera.getCamY() * mouseYndc * tanfov + camera.getViewDirection()) * camera.getFar();

	m_callbackAll = MousePickCallbackAll(BltContext::VectorFrom(rayStartWorld), BltContext::VectorFrom(rayEndWorld), BltContext::MOUSEPICKER, BltContext::PICKABLE_OBJECT);
	bltContext.dynamicsWorld->rayTest(m_callbackAll.m_origin, m_callbackAll.m_target, m_callbackAll);

	if (m_callbackAll.hasHit()) {
		float fraction = 1.0f;
		bool found = false;

		for (int i = 0; i < m_callbackAll.m_hitFractions.size(); i++) {
			if (fraction >= m_callbackAll.m_hitFractions[i] && !found) {
				fraction = m_callbackAll.m_hitFractions[i];
				m_callbackAll.index = std::find(collisonObjects.begin(), collisonObjects.end(), m_callbackAll.m_collisionObjects[i]) == collisonObjects.end() ? i : m_callbackAll.index;
				if (m_callbackAll.m_collisionObjects[i] == collisonObject) {
					found = true;
				}
			}

			if (m_callbackAll.m_collisionObjects[i]->getUserIndex() == userIndex1) {
				m_callbackAll.m_userPointer2 = m_callbackAll.m_collisionObjects[i]->getUserPointer();
				if (found) {
					break;
				}
			}
		}
		m_pickingDistance = (m_callback.m_hitPointWorld - m_callback.m_origin).length();
		m_callbackAll.m_userIndex1 = m_callbackAll.m_collisionObjects[m_callbackAll.index]->getUserIndex();
		m_callbackAll.m_userPointer1 = m_callbackAll.m_collisionObjects[m_callbackAll.index]->getUserPointer();
		m_callbackAll.m_collisionObject = const_cast<btCollisionObject*>(m_callbackAll.m_collisionObjects[m_callbackAll.index]);
		return collisonObject == nullptr ? true : found;
	}else {
		return false;
	}
}

const bool MousePicker::clickOrthographic(unsigned int posX, unsigned int posY, const Camera& camera, btCollisionObject* collisonObject1, btCollisionObject* collisonObject2) const {
	float mouseXndc = (2.0f * posX) / static_cast<float>(Application::Width) - 1.0f;
	float mouseYndc = 1.0f - (2.0f * posY) / static_cast<float>(Application::Height);

	float scaleX = (camera.getRightOrthographic() - camera.getLeftOrthographic()) * 0.5f;
	float scaleY = (camera.getTopOrthographic() - camera.getBottomOrthographic()) * 0.5f;
	float scaleZ = (camera.getFarOrthographic() - camera.getNearOrthographic()) * 0.5f;

	Vector3f rayStartWorld = camera.getPosition() + camera.getCamX() * scaleX * mouseXndc + camera.getCamY() * scaleY * mouseYndc + camera.getCamZ() * scaleZ;
	Vector3f rayEndWorld = camera.getPosition() + camera.getCamX() * scaleX * mouseXndc + camera.getCamY() * scaleY * mouseYndc + camera.getViewDirection() * scaleZ;

	m_callback = MousePickCallback(BltContext::VectorFrom(rayStartWorld), BltContext::VectorFrom(rayEndWorld), BltContext::MOUSEPICKER, BltContext::PICKABLE_OBJECT);
	bltContext.dynamicsWorld->rayTest(m_callback.m_origin, m_callback.m_target, m_callback);

	if (m_callback.hasHit() && m_callback.btCollisionWorld::RayResultCallback::m_collisionObject != collisonObject2) {
		m_pickingDistance = (m_callback.m_hitPointWorld - m_callback.m_origin).length();
		m_callback.m_collisionObject = const_cast<btCollisionObject*>(m_callback.btCollisionWorld::RayResultCallback::m_collisionObject);
		m_callback.m_userIndex = m_callback.m_collisionObject->getUserIndex();
		m_callback.m_userPoiner = m_callback.m_collisionObject->getUserPointer();
		return collisonObject1 == nullptr ? true : collisonObject1 == m_callback.m_collisionObject;
	}else {
		return false;
	}
}

const bool MousePicker::clickOrthographicAll(unsigned int posX, unsigned int posY, const Camera& camera, const btCollisionObject* collisonObject, const std::vector<btCollisionObject*>& collisonObjects, int userIndex1) const {
	float mouseXndc = (2.0f * posX) / static_cast<float>(Application::Width) - 1.0f;
	float mouseYndc = 1.0f - (2.0f * posY) / static_cast<float>(Application::Height);

	float scaleX = (camera.getRightOrthographic() - camera.getLeftOrthographic()) * 0.5f;
	float scaleY = (camera.getTopOrthographic() - camera.getBottomOrthographic()) * 0.5f;
	float scaleZ = (camera.getFarOrthographic() - camera.getNearOrthographic()) * 0.5f;

	Vector3f rayStartWorld = camera.getPosition() + camera.getCamX() * scaleX * mouseXndc + camera.getCamY() * scaleY * mouseYndc + camera.getCamZ() * scaleZ;
	Vector3f rayEndWorld = camera.getPosition() + camera.getCamX() * scaleX * mouseXndc + camera.getCamY() * scaleY * mouseYndc + camera.getViewDirection() * scaleZ;

	m_callbackAll = MousePickCallbackAll(BltContext::VectorFrom(rayStartWorld), BltContext::VectorFrom(rayEndWorld), BltContext::MOUSEPICKER, BltContext::PICKABLE_OBJECT);
	bltContext.dynamicsWorld->rayTest(m_callbackAll.m_origin, m_callbackAll.m_target, m_callbackAll);

	if (m_callbackAll.hasHit()) {
		std::vector<size_t> idx(m_callbackAll.m_hitFractions.size());
		std::iota(idx.begin(), idx.end(), 0);
		stable_sort(idx.begin(), idx.end(), [&v = m_callbackAll.m_hitFractions](size_t i1, size_t i2) {return v[i2] < v[i1]; });

		float fraction = 1.0f;
		bool found = false;

		for (int i = 0; i < m_callbackAll.m_hitFractions.size(); i++) {
			size_t index = idx[i];
			if (fraction >= m_callbackAll.m_hitFractions[index] && !found) {
				fraction = m_callbackAll.m_hitFractions[index];
				m_callbackAll.index = std::find(collisonObjects.begin(), collisonObjects.end(), m_callbackAll.m_collisionObjects[index]) == collisonObjects.end() ? index : m_callbackAll.index;

				if (m_callbackAll.m_collisionObjects[index] == collisonObject) {
					found = true;
				}
			}

			if (m_callbackAll.m_collisionObjects[index]->getUserIndex() == userIndex1) {
				m_callbackAll.m_userPointer2 = m_callbackAll.m_collisionObjects[i]->getUserPointer();
				if (found) {
					break;
				}
			}
		}
		m_pickingDistance = (m_callback.m_hitPointWorld - m_callback.m_origin).length();
		m_callbackAll.m_userIndex1 = m_callbackAll.m_collisionObjects[m_callbackAll.index]->getUserIndex();
		m_callbackAll.m_userPointer1 = m_callbackAll.m_collisionObjects[m_callbackAll.index]->getUserPointer();
		m_callbackAll.m_collisionObject = const_cast<btCollisionObject*>(m_callbackAll.m_collisionObjects[m_callbackAll.index]);
		return collisonObject == nullptr ? true : found;
	}else {
		return false;
	}
}

const MousePickCallback& MousePicker::getCallback() const {
	return m_callback;
}

const MousePickCallbackAll& MousePicker::getCallbackAll() const {
	return m_callbackAll;
}

float MousePicker::getPickingDistance() {
	return m_pickingDistance;
}

void MousePicker::setHasPicked(bool value) {
	m_hasPicked = value;
}

void MousePicker::setIsActivated(bool isactivated) {
	m_isActivated = isactivated;
}