#pragma once

#include <Physics/BltContext.h>

#include <engine/animation/AnimationController.h>
#include <engine/scene/ShapeNode.h>
#include <engine/Clock.h>
#include <engine/Camera.h>


#include "Character.h"

class Lift;
class KinematicCharacterController;
class CharacterSkinned : public Character {

	const float MOVE_SPEED = 8.0f;
	const float JUMP_TIMER = 1.0f;

	class QueInput {
	public:
		QueInput() : m_input(UINT_MAX), m_holdTime(1200) {}

		void setInput(unsigned input) {
			m_input = input;
			m_queTimer.reset();
		}

		unsigned getInput() const {
			return m_input;
		}

		void update() {
			if (m_queTimer.getElapsedTimeMilli() >= m_holdTime) {
				m_input = UINT_MAX;
			}
		}

		bool empty() const {
			return (m_input == UINT_MAX);
		}

		void reset() {
			m_input = UINT_MAX;
		}

	protected:
		unsigned m_input;

		unsigned m_holdTime;
		Clock m_queTimer;
	};

	struct CharacterTriggerCallbackWeapon : public btCollisionWorld::ContactResultCallback {
		CharacterTriggerCallbackWeapon(Clock& timer) : damageTimer(timer) {}
		btScalar CharacterTriggerCallbackWeapon::addSingleResult(btManifoldPoint& cp, const btCollisionObjectWrapper* colObj0Wrap, int partId0, int index0, const btCollisionObjectWrapper* colObj1Wrap, int partId1, int index1) override;
		Clock& damageTimer;
	};


public:

	CharacterSkinned(const AnimatedModel& ainamtedModel, const Shape& swordShape, Lift* lift, Camera& camera);
	~CharacterSkinned();

	void update(const float dt) override;
	void fixedUpdate(float fdt) override;
	void handleCollisionWeapon(btCollisionObject* collisionObject) override;
	void OnOctreeSet(Octree* octree) override;

	const Vector4f getDummyColor() const;
private:

	enum WeaponState { Weapon_Invalid, Weapon_Unequipped, Weapon_Equipping, Weapon_Equipped, Weapon_UnEquipping, Weapon_AttackAnim };
	enum AnimLayerType { NormalLayer, WeaponLayer };
	enum WeaponDmgState { WeaponDmg_OFF, WeaponDmg_ON };

	void processWeaponAction(bool equip, bool lMouseB);
	void updateSwordTransform();

	std::string m_weaponActionAnim;
	unsigned int m_weaponActionState;
	QueInput m_queInput;
	unsigned m_comboAnimsIdx;
	std::vector<std::string> m_weaponComboAnim;
	unsigned m_weaponDmgState;

	bool m_equipWeapon;
	bool m_lMouseB;

	BoneNode* m_rightHandLocatorNode, * m_swordLocatorNode, * m_armorLocatorNode;
	ShapeNode* m_sword;

	CharacterTriggerCallbackWeapon m_characterTriggerResultWeapon;
	btRigidBody* m_swordBody;
	Clock m_damageTimer;
};