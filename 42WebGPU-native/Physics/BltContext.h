#pragma once

#include <vector>
#include <type_traits>
#include <btBulletDynamicsCommon.h>
#include <BulletCollision/CollisionDispatch/btGhostObject.h>
#include <BulletDynamics/Character/btKinematicCharacterController.h>
#include "BltDebugDrawer.h"

#define MAX_SIMULATION_SUBSTEPS   0

class Shape;
class Mesh;
class Model;

struct BltContext;
extern BltContext bltContext;

extern "C" {
	void bltInit();
	void bltShutDown();
	void bltDeleteCollisionObjects();
	void bltDeleteCollisionObject(btCollisionObject* obj);

	void bltStepSimulation(btScalar timeStep);
	void bltTickCallback(btDynamicsWorld* world, btScalar timeStep);
}

struct PhysicsRaycastResult {
	PhysicsRaycastResult() : 
		position(btVector3(0.0f, 0.0f, 0.0f)), 
		normal(btVector3(0.0f, 0.0f, 0.0f)), 
		distance(HUGE_VALF), 
		hitFraction(1.0f), 
		body(nullptr) {
	}

	bool operator !=(const PhysicsRaycastResult& rhs) const {
		return position != rhs.position || normal != rhs.normal || distance != rhs.distance || body != rhs.body;
	}

	btVector3 position;
	btVector3 normal;
	float distance;
	float hitFraction;
	btRigidBody* body;
};

template <typename T>
using IsIndexable = std::void_t<decltype(std::declval<const T&>()[0])>;
struct BltContext {

	enum CollisionTypes {
		FLOOR = 1,
		RENDERABLE_OBJECT = 2,
		RAY = 4,
		PICKABLE_OBJECT = 8,
		CAMERA = 16,
		CHARACTER = 32,
		TRIGGER = 64,
		CAR = 128,
		MOUSEPICKER = 256,
		SPHERE = 512,
		DUMMY = 1024,
		SWORD = 2048,
		TRIGGER_1 = 4096,
		TRIGGER_2 = 8192,
		ENEMY = 16384,
		CUBE = 32768,
		COL_FORCE_8BIT = 0xFFFF
	};

	friend void bltInit();
	friend void bltShutDown();

	btCollisionShape* createCollisionShape(const std::vector<float>& vertices, const btVector3& scale = btVector3(1.0f, 1.0f, 1.0f));
	btCollisionShape* createCollisionShape(const std::vector<float>& vertices, const std::vector<unsigned int>& indices, unsigned int stride, const btVector3& scale = btVector3(1.0f, 1.0f, 1.0f));

	btCollisionShape* createCollisionShape(const Shape* shape, const btVector3& scale = btVector3(1.0f, 1.0f, 1.0f));
	btCollisionShape* createCollisionShape(const Shape* shape, float scale = 1.0f);

	btCollisionShape* createCollisionShape(const Mesh* mesh, const btVector3& scale = btVector3(1.0f, 1.0f, 1.0f));
	btCollisionShape* createCollisionShape(const Mesh* mesh, float scale = 1.0f);

	std::vector<btCollisionShape*> createCollisionShapes(const Model* model, const btVector3& scale = btVector3(1.0f, 1.0f, 1.0f));
	std::vector<btCollisionShape*>createCollisionShapes(const Model* model, float scale = 1.0f);

	btCollisionObject* addStaticObject(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr);
	btCollisionObject* addStaticTrigger(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr);

	btCollisionObject* addKinematicObject(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr);
	btCollisionObject* addKinematicTrigger(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr);

	btRigidBody* addStaticRigidBody(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr);
	btRigidBody* addKinematicRigidBody(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, void* userPointer = nullptr, bool useMotionState = true);
	btRigidBody* addRigidBody(float mass, const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup = 1, int collisionFilterMask = -1, unsigned int collisionFlag = btCollisionObject::CF_DYNAMIC_OBJECT, void* userPointer = nullptr);

	void raycastSingleSegmented(PhysicsRaycastResult& result, const btVector3& origin, const btVector3& direction, float maxDistance, float segmentDistance, int collisionFilterGroup = 1, int collisionFilterMask = -1);
	float sweepSphere(const btVector3& from, const btVector3& to, float radius, int collisionFilterGroup = 1, int collisionFilterMask = -1);

	btDiscreteDynamicsWorld* dynamicsWorld;
	BltDebugDrawer debugDrawer;

	static btTransform BtTransform();
	static btTransform BtTransform(const btVector3& origin);
	static btTransform BtTransform(const btVector3& origin, const btQuaternion& orientation);
	static btTransform BtTransform(const btQuaternion& orientation, const btVector3& origin);

	template <typename V, typename = IsIndexable<V>>
	static btTransform BtTransform(const V& origin) {
		return btTransform(btQuaternion::getIdentity(), btVector3(origin[0], origin[1], origin[2]));
	}

	template <typename V, typename = IsIndexable<V>>
	static btTransform BtTransform(const V& axis, float degrees) {
		return btTransform(btQuaternion(btVector3(axis[0], axis[1], axis[2]), btRadians(degrees)));
	}

	template <typename V, typename = IsIndexable<V>>
	static btTransform BtTransform(const V& origin, const V& axis, float degrees) {
		return btTransform(
			btQuaternion(btVector3(axis[0], axis[1], axis[2]), btRadians(degrees)),
			btVector3(origin[0], origin[1], origin[2])
		);
	}

	template <typename V, typename Q, typename = IsIndexable<V>, typename = IsIndexable<Q>>
	static btTransform BtTransform(const V& origin, const Q& rotation) {
		return btTransform(
			btQuaternion(rotation[0], rotation[1], rotation[2], rotation[3]),
			btVector3(origin[0], origin[1], origin[2])
		);
	}

	template <typename V, typename = IsIndexable<V>>
	static btVector3 VectorFrom(const V& vector) {
		return btVector3(vector[0], vector[1], vector[2]);
	}

	template <typename Q, typename = IsIndexable<Q>>
	static btQuaternion QuaternionFrom(const Q& quaternion) {
		return btQuaternion(quaternion[0], quaternion[1], quaternion[2], quaternion[3]);
	}

private:

	btCollisionDispatcher* dispatcher;
	btBroadphaseInterface* broadphase;
	btSequentialImpulseConstraintSolver* constraintSolver;
	btDefaultCollisionConfiguration* collisionConfiguration;	
};