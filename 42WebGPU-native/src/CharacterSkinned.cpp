#include <engine/input/Mouse.h>
#include <engine/input/Keyboard.h>
#include <engine/scene/AnimationNode.h>
#include <engine/utils/BinaryIO.h>

#include "CharacterSkinned.h"
#include "KinematicCharacterController.h"
#include "Lift.h"
#include "Globals.h"

CharacterSkinned::CharacterSkinned(const AnimatedModel& ainamtedModel, const Shape& swordShape, Lift* lift, Camera& camera) :
	Character(ainamtedModel, lift, camera),
	m_weaponActionState(Weapon_Invalid),
	m_comboAnimsIdx(0), 
	m_equipWeapon(false), 
	m_lMouseB(false),  
	m_characterTriggerResultWeapon(m_damageTimer), 
	m_weaponDmgState(WeaponDmg_OFF) {

	m_weaponComboAnim.push_back("girl_slash_1");
	m_weaponComboAnim.push_back("girl_slash_2");
	m_weaponComboAnim.push_back("girl_slash_3");

	m_weaponActionState = Weapon_Unequipped;
	m_armorLocatorNode = getRootBone();
	m_rightHandLocatorNode = getRootBone()->SceneNode::findChild<BoneNode>("RighthandLocator", true);
	BoneNode* m_backLocatorNode = getRootBone()->SceneNode::findChild<BoneNode>("BackLocator", true);
	m_swordLocatorNode = m_backLocatorNode->addChild<BoneNode>();
	m_swordLocatorNode->setPosition(-2.52264f, 1.71661e-05f, 22.4404f);

	m_sword = new ShapeNode(swordShape);
	m_sword->setSortKey(12);
	m_swordLocatorNode->addChild(m_sword);

	Vector3f offset = Quaternion::Rotate(m_swordLocatorNode->getWorldOrientation(), Vector3f(0.0f, 0.0f, -0.65f));
	m_swordBody = Physics::AddRigidBody(
		0.0f,
		Physics::BtTransform(
			Physics::VectorFrom(m_swordLocatorNode->getWorldPosition() + offset),
			Physics::QuaternionFrom(m_swordLocatorNode->getWorldOrientation(false))
		),
		new btBoxShape(btVector3(0.25f, 0.15f, 1.2f) * 0.5f),
		Physics::collisiontypes::SWORD,
		Physics::collisiontypes::DUMMY,
		btCollisionObject::CF_KINEMATIC_OBJECT | btCollisionObject::CF_NO_CONTACT_RESPONSE
	);
	m_swordBody->forceActivationState(DISABLE_DEACTIVATION);
	m_swordBody->setUserPointer(this);
}

CharacterSkinned::~CharacterSkinned() {

}

void CharacterSkinned::fixedUpdate(float fdt) {
	Keyboard &keyboard = Keyboard::instance();

	// Update the in air timer. Reset if grounded
	if (!m_onGround)
		m_inAirTimer += fdt;
	else
		m_inAirTimer = 0.0f;
	// When character has been in air less than 1/10 second, it's still interpreted as being on ground
	bool softGrounded = m_inAirTimer < INAIR_THRESHOLD_TIME;

	// Update movement & animation
	const Quaternion& rot = getOrientation();
	Vector3f moveDir = Vector3f::ZERO;
	m_onGround = m_kinematicController->onGround();
	// Velocity on the XZ plane
	//const Vector3f velocity = m_kinematicController->GetLinearVelocity();
	//Vector3f planeVelocity(velocity[0], 0.0f, velocity[2]);

	if (keyboard.keyDown(Keyboard::KEY_W))
		moveDir += Vector3f::BACKWARD;
	if (keyboard.keyDown(Keyboard::KEY_S))
		moveDir += Vector3f::FORWARD;
	if (keyboard.keyDown(Keyboard::KEY_A))
		moveDir += Vector3f::LEFT;
	if (keyboard.keyDown(Keyboard::KEY_D))
		moveDir += Vector3f::RIGHT;

	m_weaponDmgState = WeaponDmg_OFF;
	unsigned int prevState = m_weaponActionState;
	processWeaponAction(m_equipWeapon, m_lMouseB);
	m_equipWeapon = false;
	m_lMouseB = false;
	
	if (m_weaponActionState == Weapon_AttackAnim) {
		float time = m_animationController->getTime(m_weaponActionAnim);
		if (m_comboAnimsIdx == 0 && 0.2f < time && time < 0.8f)
			m_weaponDmgState = WeaponDmg_ON;
		else if (m_comboAnimsIdx == 1 && 0.2f < time && time < 0.9f)
			m_weaponDmgState = WeaponDmg_ON;
		else if (m_comboAnimsIdx == 2 && 0.4f < time && time < 0.9f)
			m_weaponDmgState = WeaponDmg_ON;

		if (prevState == Weapon_Equipped){
			m_kinematicController->setLinearVelocity(Vector3f::ZERO);
		}

		m_onGround = false;
		return;
	}

	// Normalize move vector so that diagonal strafing is not faster
	if (moveDir.lengthSq() > 0.0f)
		Vector3f::Normalize(moveDir);

	// rotate movedir
	m_curMoveDir = Quaternion::Rotate(rot, moveDir);

	m_kinematicController->setWalkDirection(m_curMoveDir * (softGrounded ? MOVE_FORCE : INAIR_MOVE_FORCE));

	if (softGrounded){
		m_isJumping = false;
		// Jump. Must release jump control between jumps
		if (keyboard.keyDown(Keyboard::KEY_SPACE)){
			m_isJumping = true;
			if (m_okToJump){
				m_okToJump = false;
				m_jumpStarted = true;
				m_kinematicController->jump();

				m_animationController->stopLayer(0);
				m_animationController->playExclusive("girl_jump_start", 0, false, 0.2f);
				m_animationController->setTime("girl_jump_start", 0);
			}
		}else{
			m_okToJump = true;
		}
	}

	if (!m_onGround || m_jumpStarted) {
		if (m_jumpStarted) {
			if (m_animationController->isAtEnd("girl_jump_start")) {
				m_animationController->playExclusive("girl_jump_loop", 0, true, 0.3f);
				m_animationController->setTime("girl_jump_loop", 0);
				m_jumpStarted = false;
			}
		}else {
			const float maxDistance = 50.0f;
			const float segmentDistance = 10.01f;
			PhysicsRaycastResult result;

			Physics::RaycastSingleSegmented(result, getPosition(), Vector3f::DOWN, maxDistance, segmentDistance, Physics::collisiontypes::RAY, Physics::collisiontypes::FLOOR);
			if (result.distance > 0.7f) {
				m_animationController->playExclusive("girl_jump_loop", 0, true, 0.2f);
			}else if (result.body == NULL){
			    // fall to death animation
			}
		}
	}else {
		// Play walk animation if moving on ground, otherwise fade it out
		if ((softGrounded) && !moveDir.compare(Vector3f::ZERO, EPSILON)) {
			m_animationController->playExclusive("girl_run", 0, true, 0.2f);
		}else {
			m_animationController->playExclusive("girl_idle", 0, true, 0.2f);
		}

		// Set walk animation speed proportional to velocity
		 //float spd = Math::Clamp(planeVelocity.length() * 0.3f, 0.5f, 2.0f);
		 //m_animationController->SetSpeed("girl_run", spd);
	}

}

void CharacterSkinned::update(const float dt) {
	Keyboard &keyboard = Keyboard::instance();
	Mouse &mouse = Mouse::instance();
	m_equipWeapon = keyboard.keyPressed(Keyboard::KEY_Q) | m_equipWeapon;
	m_lMouseB = mouse.buttonPressed(Mouse::BUTTON_LEFT) | m_lMouseB;

	AnimatedEntity::update(dt);
	updateSwordTransform();
}

void CharacterSkinned::processWeaponAction(bool equip, bool lMouseB) {
	m_queInput.update();

	// eval state
	switch (m_weaponActionState) {

	case Weapon_Unequipped:
		if (equip) {
			m_weaponActionAnim = "girl_unsheath";
			m_animationController->play(m_weaponActionAnim, WeaponLayer, false, 0.0f);
			m_animationController->setTime(m_weaponActionAnim, 0.0f);

			auto swordPtr = m_swordLocatorNode->detachChild(m_sword);
			m_rightHandLocatorNode->attachChild(std::move(swordPtr));
			m_sword->OnTransformChanged();
			m_weaponActionState = Weapon_Equipping;
		}
		break;

	case Weapon_Equipping:
		if (lMouseB && m_queInput.empty()) {
			m_queInput.setInput(Mouse::BUTTON_LEFT);
		}

		m_animationController->play(m_weaponActionAnim, WeaponLayer, false, 0.1f);

		if (m_animationController->isAtEnd(m_weaponActionAnim)) {
			if (m_queInput.empty()) {
				m_animationController->playExclusive("girl_equiped_idle", WeaponLayer, true, 0.1f);
			}
			m_weaponActionState = Weapon_Equipped;
		}
		break;
	case Weapon_Equipped:
		if (equip) {

			m_weaponActionAnim = "girl_sheath";
			m_animationController->play(m_weaponActionAnim, WeaponLayer, false, 0.1f);
			m_animationController->setTime(m_weaponActionAnim, 0.0f);
			m_weaponActionState = Weapon_UnEquipping;
			break;
		}

		if (lMouseB || !m_queInput.empty()) {
			if (m_onGround) {
				// reset input queue
				m_queInput.reset();

				m_weaponActionAnim = m_weaponComboAnim[m_comboAnimsIdx];
				if (m_animationController->playExclusive(m_weaponActionAnim, NormalLayer, false, 0.1f)) {
					m_animationController->setTime(m_weaponActionAnim, 0.0f);
					m_animationController->stopLayer(WeaponLayer);
					m_weaponActionState = Weapon_AttackAnim;
				}
			}
			else {
				if (lMouseB && m_queInput.empty()) {
					m_queInput.setInput(Mouse::BUTTON_LEFT);
				}
			}
		}
		break;
	case Weapon_UnEquipping:
		m_animationController->play(m_weaponActionAnim, WeaponLayer, false, 0.1f);
		if (m_animationController->isAtEnd(m_weaponActionAnim)) {
			m_animationController->stopLayer(WeaponLayer, 0.2f);
			auto swordPtr = m_rightHandLocatorNode->detachChild(m_sword);
			m_swordLocatorNode->attachChild(std::move(swordPtr));
			m_sword->OnTransformChanged();
			m_weaponActionState = Weapon_Unequipped;			
		}
		break;
	case Weapon_AttackAnim:
		if (lMouseB && m_queInput.empty()) {
			m_queInput.setInput(Mouse::BUTTON_LEFT);
		}

		m_animationController->playExclusive(m_weaponActionAnim, NormalLayer, false, 0.1f);
		AnimationState* state = m_animationController->getAnimationState(m_weaponActionAnim);

		if (m_animationController->isAtEnd(m_weaponActionAnim)) {

			if (m_queInput.empty()) {
				m_comboAnimsIdx = 0;
				m_animationController->playExclusive("girl_equiped_idle", WeaponLayer, true, 0.1f);
			}else {
				m_comboAnimsIdx = ++m_comboAnimsIdx % m_weaponComboAnim.size();
			}

			m_weaponActionState = Weapon_Equipped;
		}

		break;
	}
}

void CharacterSkinned::updateSwordTransform() {
	if (!m_sword)
		return;

	m_sword->OnTransformChanged();

	if (m_swordBody) {
		Vector3f offset = Quaternion::Rotate(m_sword->getWorldOrientation(), Vector3f(0.0f, 0.0f, -0.65f));
		btTransform trans = Physics::BtTransform(
			Physics::VectorFrom(m_sword->getWorldPosition() + offset),
			Physics::QuaternionFrom(m_sword->getWorldOrientation(false))
		);
		m_swordBody->setWorldTransform(trans);
		if (m_swordBody->getMotionState()) {
			m_swordBody->getMotionState()->setWorldTransform(trans);
		}
	}
}

void CharacterSkinned::OnOctreeSet(Octree* octree) {
	AnimatedEntity::OnOctreeSet(octree);
	if (m_sword) {
		m_sword->OnOctreeSet(octree);
	}
}

void CharacterSkinned::handleCollisionWeapon(btCollisionObject* collisionObject) {
	if (m_weaponDmgState == WeaponDmg_OFF){
		return;
	}
	Physics::GetDynamicsWorld()->contactPairTest(m_swordBody, collisionObject, m_characterTriggerResultWeapon);
}

btScalar CharacterSkinned::CharacterTriggerCallbackWeapon::addSingleResult(btManifoldPoint& cp, const btCollisionObjectWrapper* colObj0Wrap, int partId0, int index0, const btCollisionObjectWrapper* colObj1Wrap, int partId1, int index1) {	
	if(damageTimer.getElapsedTimeMilli() > 400u)
		damageTimer.reset();
	return 0;
}

const Vector4f CharacterSkinned::getDummyColor() const {
	return m_damageTimer.getElapsedTimeMilli() < 400u ? Vector4f(1.0f, 0.0f, 0.0f, 1.0f) : Vector4f(0.70064f, 0.23256f, 0.0f, 1.0f);
}