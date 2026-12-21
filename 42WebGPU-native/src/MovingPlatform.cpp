#include "MovingPlatform.h"

MovingPlatform::MovingPlatform() : m_maxLiftSpeed(5.0f), m_minLiftSpeed(1.5f), m_curLiftSpeed(0.0f) {

}

MovingPlatform::~MovingPlatform() {

}

void MovingPlatform::initialize(ShapeNode* shapeNode, btCollisionObject* collisionObject, const Vector3f &finishPosition) {

	m_shapeNode = shapeNode;
	m_collisionObject = collisionObject;

	m_initialPosition = shapeNode->getWorldPosition();
	m_finishPosition = finishPosition;
	m_directionToFinish = Vector3f::Normalize(m_finishPosition - m_initialPosition);

	m_platformState = PLATFORM_STATE_MOVETO_FINISH;
	m_curLiftSpeed = m_maxLiftSpeed;
}

ShapeNode* MovingPlatform::getShapeNode() {
	return m_shapeNode;
}

void MovingPlatform::setPlatformSpeed(float maxLiftSpeed) { 
	m_maxLiftSpeed = maxLiftSpeed; 
}

void MovingPlatform::fixedUpdate(float fdt) {
	Vector3f platformPos = m_shapeNode->getPosition();
	Vector3f newPos = platformPos;

	// move platform
	if (m_platformState == PLATFORM_STATE_MOVETO_FINISH){
		Vector3f curDistance = m_finishPosition - platformPos;
		float dist = curDistance.length();
		Vector3f curDirection = Vector3f::Normalize(curDistance);			
		float dotd = Vector3f::Dot(m_directionToFinish, curDirection);

		if (dotd > 0.0f){
			// slow down near the end
			if (dist < 1.0f){
				m_curLiftSpeed *= 0.92f;
			}
			m_curLiftSpeed = Math::Clamp(m_curLiftSpeed, m_minLiftSpeed, m_maxLiftSpeed);
			newPos += curDirection * m_curLiftSpeed * fdt;

		}else{
			newPos = m_finishPosition;
			m_curLiftSpeed = m_maxLiftSpeed;
			m_platformState = PLATFORM_STATE_MOVETO_START;
		}		
		m_shapeNode->setPosition(newPos);

		btTransform trans = Physics::BtTransform(Physics::VectorFrom(newPos));
		m_collisionObject->setWorldTransform(trans);
		if (btRigidBody* body = btRigidBody::upcast(m_collisionObject)) {
			if (body->getMotionState()) {
				body->getMotionState()->setWorldTransform(trans);
			}
		}

	}else if (m_platformState == PLATFORM_STATE_MOVETO_START){
		Vector3f curDistance = m_initialPosition - platformPos;
		float dist = curDistance.length();
		Vector3f curDirection = Vector3f::Normalize(curDistance);
		float dotd = Vector3f::Dot(m_directionToFinish, curDirection);

		if (dotd < 0.0f){
			// slow down near the end
			if (dist < 1.0f){
				m_curLiftSpeed *= 0.92f;
			}
			m_curLiftSpeed = Math::Clamp(m_curLiftSpeed, m_minLiftSpeed, m_maxLiftSpeed);
			newPos += curDirection * m_curLiftSpeed * fdt;

		}else{
			newPos = m_initialPosition;
			m_curLiftSpeed = m_maxLiftSpeed;
			m_platformState = PLATFORM_STATE_MOVETO_FINISH;
		}

		m_shapeNode->setPosition(newPos);
		btTransform trans = Physics::BtTransform(Physics::VectorFrom(newPos));
		m_collisionObject->setWorldTransform(trans);
		if (btRigidBody* body = btRigidBody::upcast(m_collisionObject)) {
			if (body->getMotionState()) {
				body->getMotionState()->setWorldTransform(trans);
			}
		}
	}
}