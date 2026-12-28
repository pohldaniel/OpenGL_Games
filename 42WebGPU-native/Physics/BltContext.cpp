#include <engine/shape/Shape.h>
#include <engine/Model.h>
#include <engine/Mesh.h>

#include "BltContext.h"

BltContext bltContext = {};

void bltTickCallback(btDynamicsWorld* world, btScalar timeStep) {
	
}

void bltInit() {
	bltContext.collisionConfiguration = new btDefaultCollisionConfiguration();
	bltContext.dispatcher = new btCollisionDispatcher(bltContext.collisionConfiguration);
	bltContext.broadphase = new btAxisSweep3(btVector3(-1000.0f, -1000.0f, -1000.0f), btVector3(1000.0f, 1000.0f, 1000.0f));
	bltContext.constraintSolver = new btSequentialImpulseConstraintSolver();

	bltContext.dynamicsWorld = new btDiscreteDynamicsWorld(bltContext.dispatcher, bltContext.broadphase, bltContext.constraintSolver, bltContext.collisionConfiguration);
	bltContext.dynamicsWorld->setGravity(btVector3(0.0f, -9.81f, 0.0f));
	bltContext.dynamicsWorld->getDispatchInfo().m_useContinuous = true;
	bltContext.dynamicsWorld->getSolverInfo().m_splitImpulse = false;
	bltContext.dynamicsWorld->setSynchronizeAllMotionStates(true);
	//bltContext.dynamicsWorld->setInternalTickCallback(bltTickCallback);
	bltContext.dynamicsWorld->setDebugDrawer(&bltContext.debugDrawer);

}

void bltShutDown() {
	if (bltContext.debugDrawer.isInitialized())
		bltContext.debugDrawer.shutDown();

	bltDeleteCollisionObjects();
	if (bltContext.dynamicsWorld) {
		delete bltContext.dynamicsWorld;
		bltContext.dynamicsWorld = nullptr;
	}

	if (bltContext.constraintSolver) {
		delete bltContext.constraintSolver;
		bltContext.constraintSolver = nullptr;
	}

	if (bltContext.broadphase) {
		delete bltContext.broadphase;
		bltContext.broadphase = nullptr;
	}

	if (bltContext.dispatcher) {
		delete bltContext.dispatcher;
		bltContext.dispatcher = nullptr;
	}

	if (bltContext.collisionConfiguration) {
		delete bltContext.collisionConfiguration;
		bltContext.collisionConfiguration = nullptr;
	}
}

void bltDeleteCollisionObjects() {
	std::vector<btCollisionShape*> shapes;
	for (int i = bltContext.dynamicsWorld->getNumCollisionObjects() - 1; i >= 0; i--) {
		btCollisionObject* obj = bltContext.dynamicsWorld->getCollisionObjectArray()[i];
		btRigidBody* body = btRigidBody::upcast(obj);

		if (body && body->getMotionState()) {
			delete body->getMotionState();
			body->setMotionState(nullptr);
		}

		if (body && body->getCollisionShape() && std::find(shapes.begin(), shapes.end(), body->getCollisionShape()) == shapes.end()) {
			shapes.push_back(body->getCollisionShape());
			delete body->getCollisionShape();
			body->setCollisionShape(nullptr);
		}

		btGhostObject* ghostObject = btPairCachingGhostObject::upcast(obj);

		if (ghostObject && ghostObject->getCollisionShape() && std::find(shapes.begin(), shapes.end(), ghostObject->getCollisionShape()) == shapes.end()) {
			shapes.push_back(ghostObject->getCollisionShape());
			delete ghostObject->getCollisionShape();
			ghostObject->setCollisionShape(nullptr);
		}

		bltContext.dynamicsWorld->removeCollisionObject(obj);
		delete obj;
	}

	for (int i = bltContext.dynamicsWorld->getNumConstraints() - 1; i >= 0; i--) {
		btTypedConstraint* constraint = bltContext.dynamicsWorld->getConstraint(i);
		bltContext.dynamicsWorld->removeConstraint(constraint);
		delete constraint;
	}
}

void bltDeleteCollisionObject(btCollisionObject* obj) {
	btRigidBody* body = btRigidBody::upcast(obj);

	if (body && body->getMotionState()) {
		delete body->getMotionState();
		body->setMotionState(nullptr);
	}

	if (body && body->getCollisionShape()) {
		delete body->getCollisionShape();
		body->setCollisionShape(nullptr);
	}

	btGhostObject* ghostObject = btPairCachingGhostObject::upcast(obj);

	if (ghostObject && ghostObject->getCollisionShape()) {
		delete ghostObject->getCollisionShape();
		ghostObject->setCollisionShape(nullptr);
	}

	bltContext.dynamicsWorld->removeCollisionObject(obj);
	delete obj;
}

void bltStepSimulation(btScalar timeStep) {
	int numSimSteps = bltContext.dynamicsWorld->stepSimulation(timeStep, MAX_SIMULATION_SUBSTEPS, timeStep);
}

btCollisionShape* BltContext::createCollisionShape(const std::vector<float>& vertices, const btVector3& scale) {
	btTriangleMesh* mesh = new btTriangleMesh();
	for (size_t i = 0; i < vertices.size() / 9; i++) {
		btVector3 vertex0(vertices[i * 9], vertices[i * 9 + 1], vertices[i * 9 + 2]);
		btVector3 vertex1(vertices[i * 9 + 3], vertices[i * 9 + 4], vertices[i * 9 + 5]);
		btVector3 vertex2(vertices[i * 9 + 6], vertices[i * 9 + 7], vertices[i * 9 + 8]);
		mesh->addTriangle(vertex0, vertex1, vertex2);
	}

	btBvhTriangleMeshShape* shape = new btBvhTriangleMeshShape(mesh, true);
	shape->setLocalScaling(scale);

	return shape;
}

btCollisionShape* BltContext::createCollisionShape(const std::vector<float>& vertices, const std::vector<unsigned int>& indices, unsigned int stride, const btVector3& scale) {
	btTriangleIndexVertexArray* tiva = new btTriangleIndexVertexArray(
		indices.size() / 3u,
		(int*)(&indices[0]),
		3 * sizeof(unsigned int),
		vertices.size() / stride,
		(btScalar*)(&vertices[0]),
		stride * sizeof(float)
	);
	btBvhTriangleMeshShape* shape = new btBvhTriangleMeshShape(tiva, true);
	shape->setLocalScaling(scale);

	return shape;
}

btCollisionShape* BltContext::createCollisionShape(const Shape* shape, const btVector3& scale) {
	return createCollisionShape(shape->getVertexBuffer(), shape->getIndexBuffer(), shape->getStride(), scale);
}

btCollisionShape* BltContext::createCollisionShape(const Shape* shape, float scale) {
	return createCollisionShape(shape, btVector3(scale, scale, scale));
}

btCollisionShape* BltContext::createCollisionShape(const Mesh* mesh, const btVector3& scale) {
	return createCollisionShape(mesh->getVertexBuffer(), mesh->getIndexBuffer(), mesh->getStride(), scale);
}

btCollisionShape* BltContext::createCollisionShape(const Mesh* mesh, float scale) {
	return createCollisionShape(mesh, btVector3(scale, scale, scale));
}

std::vector<btCollisionShape*> BltContext::createCollisionShapes(const Model* model, const btVector3& scale) {
	std::vector<btCollisionShape*> ret;
	for (unsigned int i = 0; i < model->getMeshes().size(); i++) {
		btCollisionShape* shape = createCollisionShape(model->getMeshes()[i], scale);
		if (shape) {
			ret.push_back(shape);
		}
	}
	return ret;
}

std::vector<btCollisionShape*> BltContext::createCollisionShapes(const Model* model, float scale) {
	return createCollisionShapes(model, btVector3(scale, scale, scale));
}


btCollisionObject* BltContext::addStaticObject(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer) {
	btCollisionObject* colObj = new btCollisionObject();
	colObj->setWorldTransform(transform);
	colObj->setCollisionShape(shape);
	colObj->setCollisionFlags(btCollisionObject::CF_STATIC_OBJECT);
	if (userPointer)
		colObj->setUserPointer(userPointer);

	dynamicsWorld->addCollisionObject(colObj, collisionFilterGroup, collisionFilterMask);
	return colObj;
}

btCollisionObject* BltContext::addStaticTrigger(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer) {
	btCollisionObject* colObj = new btCollisionObject();
	colObj->setWorldTransform(transform);
	colObj->setCollisionShape(shape);
	colObj->setCollisionFlags(btCollisionObject::CF_STATIC_OBJECT | btCollisionObject::CF_NO_CONTACT_RESPONSE);
	if (userPointer)
		colObj->setUserPointer(userPointer);

	dynamicsWorld->addCollisionObject(colObj, collisionFilterGroup, collisionFilterMask);
	return colObj;
}

btCollisionObject* BltContext::addKinematicObject(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer) {
	btCollisionObject* colObj = new btCollisionObject();
	colObj->setWorldTransform(transform);
	colObj->setCollisionShape(shape);
	colObj->setCollisionFlags(btCollisionObject::CF_KINEMATIC_OBJECT);
	if (userPointer)
		colObj->setUserPointer(userPointer);
	colObj->forceActivationState(DISABLE_DEACTIVATION);

	dynamicsWorld->addCollisionObject(colObj, collisionFilterGroup, collisionFilterMask);
	return colObj;
}

btCollisionObject* BltContext::addKinematicTrigger(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer) {
	btCollisionObject* colObj = new btCollisionObject();
	colObj->setWorldTransform(transform);
	colObj->setCollisionShape(shape);
	colObj->setCollisionFlags(btCollisionObject::CF_KINEMATIC_OBJECT | btCollisionObject::CF_NO_CONTACT_RESPONSE);
	if (userPointer)
		colObj->setUserPointer(userPointer);
	colObj->forceActivationState(DISABLE_DEACTIVATION);

	dynamicsWorld->addCollisionObject(colObj, collisionFilterGroup, collisionFilterMask);
	return colObj;
}

btRigidBody* BltContext::addStaticRigidBody(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer) {

	btDefaultMotionState* motionState = new btDefaultMotionState(transform);
	btRigidBody::btRigidBodyConstructionInfo cInfo(0.0f, motionState, shape);
	btRigidBody* body = new btRigidBody(cInfo);
	if (userPointer)
		body->setUserPointer(userPointer);
	body->setCollisionFlags(btCollisionObject::CF_STATIC_OBJECT);

	dynamicsWorld->addRigidBody(body, collisionFilterGroup, collisionFilterMask);
	return body;
}

btRigidBody* BltContext::addKinematicRigidBody(const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, void* userPointer, bool useMotionState) {
	if (useMotionState) {
		btDefaultMotionState* motionState = new btDefaultMotionState(transform);
		btRigidBody::btRigidBodyConstructionInfo cInfo(0.0f, motionState, shape);
		btRigidBody* body = new btRigidBody(cInfo);
		if (userPointer)
			body->setUserPointer(userPointer);
		body->forceActivationState(DISABLE_DEACTIVATION);
		body->setCollisionFlags(btCollisionObject::CF_KINEMATIC_OBJECT);

		dynamicsWorld->addRigidBody(body, collisionFilterGroup, collisionFilterMask);
		return body;
	}else {
		btRigidBody* body = new btRigidBody(0.0f, nullptr, shape);
		body->setWorldTransform(transform);

		if (userPointer)
			body->setUserPointer(userPointer);
		body->forceActivationState(DISABLE_DEACTIVATION);
		body->setCollisionFlags(btCollisionObject::CF_KINEMATIC_OBJECT);

		dynamicsWorld->addRigidBody(body, collisionFilterGroup, collisionFilterMask);
		return body;
	}
}

btRigidBody* BltContext::addRigidBody(float mass, const btTransform& transform, btCollisionShape* shape, int collisionFilterGroup, int collisionFilterMask, unsigned int collisionFlag, void* userPointer) {
	btVector3 localInertia(0.0f, 0.0f, 0.0f);
	if (mass != 0.0f)
		shape->calculateLocalInertia(mass, localInertia);

	btDefaultMotionState* motionState = new btDefaultMotionState(transform);
	btRigidBody::btRigidBodyConstructionInfo cInfo(mass, motionState, shape, localInertia);
	btRigidBody* body = new btRigidBody(cInfo);
	body->setCollisionFlags(collisionFlag);
	if (userPointer)
		body->setUserPointer(userPointer);

	dynamicsWorld->addRigidBody(body, collisionFilterGroup, collisionFilterMask);
	return body;
}

void BltContext::raycastSingleSegmented(PhysicsRaycastResult& result, const btVector3& origin, const btVector3& direction, float maxDistance, float segmentDistance, int collisionFilterGroup, int collisionMask) {

	btVector3 start = origin;
	btVector3 end;
	float distance;

	for (float remainingDistance = maxDistance; remainingDistance > 0; remainingDistance -= segmentDistance) {
		distance = std::min(remainingDistance, segmentDistance);

		end = origin + distance * direction;

		btCollisionWorld::ClosestRayResultCallback rayCallback(origin, end);
		rayCallback.m_collisionFilterGroup = collisionFilterGroup;
		rayCallback.m_collisionFilterMask = collisionMask;

		dynamicsWorld->rayTest(rayCallback.m_rayFromWorld, rayCallback.m_rayToWorld, rayCallback);

		if (rayCallback.hasHit()){
			result.position = rayCallback.m_hitPointWorld;
			result.normal = rayCallback.m_hitNormalWorld;
			result.distance = (result.position - origin).length();
			result.hitFraction = rayCallback.m_closestHitFraction;
			result.body = static_cast<btRigidBody*>(rayCallback.m_collisionObject->getUserPointer());

			return;
		}
		start = end;
	}
}

float BltContext::sweepSphere(const btVector3& from, const btVector3& to, float radius, int collisionFilterGroup, int collisionFilterMask) {
	btSphereShape cameraSphere(radius);

	btTransform tFrom, tTo;
	tFrom.setIdentity();
	tFrom.setOrigin(from);

	tTo.setIdentity();
	tTo.setOrigin(to);

	btCollisionWorld::ClosestConvexResultCallback cb(from, to);
	cb.m_collisionFilterGroup = collisionFilterGroup;
	cb.m_collisionFilterMask = collisionFilterMask;

	dynamicsWorld->convexSweepTest(&cameraSphere, tFrom, tTo, cb);

	return cb.m_closestHitFraction;
}

btTransform BltContext::BtTransform() {
	btTransform transform;
	transform.setIdentity();
	return transform;
}

btTransform BltContext::BtTransform(const btVector3& origin) {
	btTransform transform;
	transform.setIdentity();
	transform.setOrigin(origin);
	return transform;
}

btTransform BltContext::BtTransform(const btVector3& origin, const btQuaternion& orientation) {
	btTransform transform;
	transform.setIdentity();
	transform.setOrigin(origin);
	transform.setRotation(orientation);
	return transform;
}

btTransform BltContext::BtTransform(const btQuaternion& orientation, const btVector3& origin) {
	return btTransform(orientation, origin);
}

btTransform BltContext::BtTransform(const Vector3f& origin) {
	btTransform transform;
	transform.setIdentity();
	transform.setOrigin(btVector3(origin[0], origin[1], origin[2]));
	return transform;
}

btTransform BltContext::BtTransform(const Vector3f& axis, float degrees) {
	btTransform transform;
	transform.setIdentity();
	transform.setRotation(btQuaternion(btVector3(axis[0], axis[1], axis[2]), degrees * PI_ON_180));
	return transform;
}

btTransform BltContext::BtTransform(const Vector3f& origin, const Vector3f& axis, float degrees) {
	btTransform transform;
	transform.setIdentity();
	transform.setOrigin(btVector3(origin[0], origin[1], origin[2]));
	transform.setRotation(btQuaternion(btVector3(axis[0], axis[1], axis[2]), degrees * PI_ON_180));
	return transform;
}

btTransform BltContext::BtTransform(const Vector3f& origin, const Quaternion& rotation) {
	btTransform transform;
	transform.setIdentity();
	transform.setOrigin(btVector3(origin[0], origin[1], origin[2]));
	transform.setRotation(btQuaternion(rotation[0], rotation[1], rotation[2], rotation[3]));
	return transform;
}

Matrix4f BltContext::MatrixFrom(const btTransform& trans, const btVector3& scale) {
	btMatrix3x3 m = trans.getBasis();
	btVector3 v = trans.getOrigin();

	return Matrix4f(m[0].x() * scale[0], m[1].x() * scale[1], m[2].x() * scale[2], 0.0f,
		m[0].y() * scale[0], m[1].y() * scale[1], m[2].y() * scale[2], 0.0f,
		m[0].z() * scale[0], m[1].z() * scale[1], m[2].z() * scale[2], 0.0f,
		v.x(), v.y(), v.z(), 1.0f);
}

Matrix4f BltContext::MatrixTransposeFrom(const btTransform& trans, const btVector3& scale) {
	btMatrix3x3 m = trans.getBasis();
	btVector3 v = trans.getOrigin();

	return Matrix4f(m[0].x() * scale[0], m[0].y() * scale[1], m[0].z() * scale[2], v.x(),
		m[1].x() * scale[0], m[1].y() * scale[1], m[1].z() * scale[2], v.y(),
		m[2].x() * scale[0], m[2].y() * scale[1], m[2].z() * scale[2], v.z(),
		0.0f, 0.0f, 0.0f, 1.0f);
}

Vector3f BltContext::VectorFrom(const btVector3& vector) {
	return Vector3f(vector.x(), vector.y(), vector.z());
}

Quaternion BltContext::QuaternionFrom(const btQuaternion& quaternion) {
	return Quaternion(quaternion.x(), quaternion.y(), quaternion.z(), quaternion.w());
}

btVector3 BltContext::VectorFrom(const Vector3f& vector) {
	return btVector3(vector[0], vector[1], vector[2]);
}

btQuaternion BltContext::QuaternionFrom(const Quaternion& quaternion) {
	return btQuaternion(quaternion[0], quaternion[1], quaternion[2], quaternion[3]);
}