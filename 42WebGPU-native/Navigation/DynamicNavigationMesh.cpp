#include <cstring>
#include <cmath>
#include <algorithm>

#include <DetourCommon.h>
#include <DetourTileCache.h>
#include <DetourTileCacheBuilder.h>
#include <WebGPU/WgpDebugRenderer.h>

#include "DynamicNavigationMesh.h"
#include "Obstacle.h"
#include "CrowdManager.h"
#include "CrowdAgent.h"

static const unsigned int DEFAULT_MAX_OBSTACLES = 1024;
static const unsigned int DEFAULT_MAX_LAYERS = 16;

struct DynamicNavigationMesh::TileCacheData {
	unsigned char* data = nullptr;
	int dataSize = 0;
};

struct LinearAllocator : public dtTileCacheAlloc {
	unsigned char* buffer = nullptr;
	size_t capacity = 0;
	size_t top = 0;
	size_t high = 0;

	explicit LinearAllocator(size_t cap) {
		resize(cap);
	}

	~LinearAllocator() override {
		dtFree(buffer);
	}

	void resize(size_t cap) {
		if (buffer) {
			dtFree(buffer);
		}
		buffer = static_cast<unsigned char*>(dtAlloc(cap, DT_ALLOC_PERM));
		capacity = cap;
	}

	void reset() override {
		high = std::max(high, top);
		top = 0;
	}

	void* alloc(size_t size) override {
		if (!buffer) {
			return nullptr;
		}
		if (top + size > capacity) {
			return nullptr;
		}
		unsigned char* mem = &buffer[top];
		top += size;
		return mem;
	}

	void free(void* /*ptr*/) override {
	}
};

struct TileCompressor : public dtTileCacheCompressor {
	int maxCompressedSize(const int bufferSize) override {
		return bufferSize;
	}

	dtStatus compress(const unsigned char* buffer, const int bufferSize, unsigned char* compressed, const int maxCompressedSize, int* compressedSize) override {
		if (bufferSize > maxCompressedSize) {
			return DT_FAILURE | DT_BUFFER_TOO_SMALL;
		}
		std::memcpy(compressed, buffer, static_cast<size_t>(bufferSize));
		*compressedSize = bufferSize;
		return DT_SUCCESS;
	}

	dtStatus decompress(const unsigned char* compressed, const int compressedSize, unsigned char* buffer, const int maxBufferSize, int* bufferSize) override {
		if (compressedSize > maxBufferSize) {
			return DT_FAILURE | DT_BUFFER_TOO_SMALL;
		}
		std::memcpy(buffer, compressed, static_cast<size_t>(compressedSize));
		*bufferSize = compressedSize;
		return DT_SUCCESS;
	}
};

struct MeshProcess : public dtTileCacheMeshProcess {
	DynamicNavigationMesh* owner = nullptr;

	void process(struct dtNavMeshCreateParams* params, unsigned char* polyAreas, unsigned short* polyFlags) override {
		// Polygon-Flags für begehbare Bereiche setzen
		for (int i = 0; i < params->polyCount; ++i) {
			if (polyAreas[i] != RC_NULL_AREA) {
				polyFlags[i] = 1;
			}
		}

		if (!owner) {
			return;
		}

		// OffMeshConnections für dieses Tile eintragen
		const NavBounds tileBox(NavVec3(params->bmin), NavVec3(params->bmax));
		owner->m_buildOffMeshVerts.clear();
		owner->m_buildOffMeshRadii.clear();
		owner->m_buildOffMeshFlags.clear();
		owner->m_buildOffMeshAreas.clear();
		owner->m_buildOffMeshDir.clear();

		for (const auto& conn : owner->m_offMeshConnections) {
			const NavVec3& start = conn.getStartPosition();
			const NavVec3& end = conn.getEndPosition();
			if (tileBox.isInside(start) || tileBox.isInside(end)) {
				owner->m_buildOffMeshVerts.push_back(start);
				owner->m_buildOffMeshVerts.push_back(end);
				owner->m_buildOffMeshRadii.push_back(conn.getRadius());
				owner->m_buildOffMeshFlags.push_back(conn.getMask());
				owner->m_buildOffMeshAreas.push_back(conn.getAreaID());
				owner->m_buildOffMeshDir.push_back(conn.isBidirectional() ? DT_OFFMESH_CON_BIDIR : 0);
			}
		}

		params->offMeshConVerts = owner->m_buildOffMeshVerts.empty() ? nullptr : &owner->m_buildOffMeshVerts[0].x;
		params->offMeshConRad = owner->m_buildOffMeshRadii.data();
		params->offMeshConFlags = owner->m_buildOffMeshFlags.data();
		params->offMeshConAreas = owner->m_buildOffMeshAreas.data();
		params->offMeshConDir = owner->m_buildOffMeshDir.data();
		params->offMeshConCount = static_cast<int>(owner->m_buildOffMeshRadii.size());
	}
};

DynamicNavigationMesh::DynamicNavigationMesh() :
	NavigationMesh(),
	m_tileCache(nullptr),
	m_allocator(new LinearAllocator(32000)),
	m_compressor(new TileCompressor()),
	m_meshProcessor(new MeshProcess()),
	m_crowdManager(nullptr),
	m_maxObstacles(DEFAULT_MAX_OBSTACLES),
	m_maxLayers(DEFAULT_MAX_LAYERS),
	m_numTiles(0),
	m_drawObstacles(false) {
	static_cast<MeshProcess*>(m_meshProcessor)->owner = this;
}

DynamicNavigationMesh::~DynamicNavigationMesh() {
	releaseNavigationMesh();

	delete m_meshProcessor;
	m_meshProcessor = nullptr;

	delete m_compressor;
	m_compressor = nullptr;

	delete m_allocator;
	m_allocator = nullptr;
}
bool DynamicNavigationMesh::allocate() {
	std::vector<NavGeometryInfo> geometryList;
	for (const auto& navigable : m_navigables) {
		if (!navigable.isEnabled()) {
			continue;
		}
		for (const auto& source : navigable.getSources()) {
			if (!source.vertices || source.vertexCount == 0 || source.stride == 0) {
				continue;
			}
			NavGeometryInfo info;
			info.transform = source.worldTransform;
			info.boundingBox = source.worldBounds;
			info.source = source;
			geometryList.push_back(info);
		}
	}

	if (geometryList.empty()) {
		return false;
	}

	NavBounds totalBounds;
	for (const auto& geom : geometryList) {
		totalBounds.merge(geom.boundingBox);
	}

	totalBounds.min -= m_padding;
	totalBounds.max += m_padding;

	return allocate(totalBounds, 0);
}

bool DynamicNavigationMesh::allocate(const NavBounds& boundingBox, unsigned int maxTiles) {
	releaseNavigationMesh();

	if (!boundingBox.isDefined()) {
		return false;
	}

	m_boundingBox = boundingBox;
	const float tileEdgeLength = m_tileSize * m_cellSize;
	m_numTilesX = static_cast<unsigned int>(std::ceil((m_boundingBox.max.x - m_boundingBox.min.x) / tileEdgeLength));
	m_numTilesZ = static_cast<unsigned int>(std::ceil((m_boundingBox.max.z - m_boundingBox.min.z) / tileEdgeLength));

	return allocate(m_boundingBox, m_numTilesX, m_numTilesZ);
}

bool DynamicNavigationMesh::allocate(const NavBounds& boundingBox, unsigned int tilesX, unsigned int tilesZ) {
	releaseNavigationMesh();

	if (!boundingBox.isDefined() || tilesX == 0 || tilesZ == 0) {
		return false;
	}

	m_boundingBox = boundingBox;
	m_numTilesX = tilesX;
	m_numTilesZ = tilesZ;

	const float tileEdgeLength = m_tileSize * m_cellSize;
	unsigned int tileBits = NavLogBaseTwo(NavNextPowerOfTwo(m_numTilesX * m_numTilesZ * m_maxLayers));
	if (tileBits > 14) {
		tileBits = 14;
	}
	unsigned int polyBits = 22 - tileBits;
	unsigned int maxTiles = 1u << tileBits;
	unsigned int maxPolysPerTile = 1u << polyBits;

	dtNavMeshParams params;
	std::memset(&params, 0, sizeof(params));
	rcVcopy(params.orig, &m_boundingBox.min.x);
	params.tileWidth = tileEdgeLength;
	params.tileHeight = tileEdgeLength;
	params.maxTiles = static_cast<int>(maxTiles);
	params.maxPolys = static_cast<int>(maxPolysPerTile);

	m_navMesh = dtAllocNavMesh();
	if (!m_navMesh) {
		return false;
	}

	if (dtStatusFailed(m_navMesh->init(&params))) {
		releaseNavigationMesh();
		return false;
	}

	dtTileCacheParams tcParams;
	std::memset(&tcParams, 0, sizeof(tcParams));
	rcVcopy(tcParams.orig, &m_boundingBox.min.x);
	tcParams.cs = m_cellSize;
	tcParams.ch = m_cellHeight;
	tcParams.width = m_tileSize;
	tcParams.height = m_tileSize;
	tcParams.walkableHeight = m_agentHeight;
	tcParams.walkableRadius = m_agentRadius;
	tcParams.walkableClimb = m_agentMaxClimb;
	tcParams.maxSimplificationError = m_edgeMaxError;
	tcParams.maxTiles = static_cast<int>(m_numTilesX * m_numTilesZ * m_maxLayers);
	tcParams.maxObstacles = static_cast<int>(m_maxObstacles);

	m_tileCache = dtAllocTileCache();
	if (!m_tileCache) {
		releaseNavigationMesh();
		return false;
	}

	if (dtStatusFailed(m_tileCache->init(&tcParams, m_allocator, m_compressor, m_meshProcessor))) {
		releaseNavigationMesh();
		return false;
	}

	m_numTiles = m_numTilesX * m_numTilesZ;
	m_tileData.resize(m_numTiles);

	return initializeQuery();
}

void DynamicNavigationMesh::releaseTileCache() {
	if (m_tileCache) {
		dtFreeTileCache(m_tileCache);
		m_tileCache = nullptr;
	}
	m_tileData.clear();
	m_tileQueue.clear();
	m_numTiles = 0;
}

void DynamicNavigationMesh::releaseNavigationMesh() {
	releaseTileCache();
	NavigationMesh::releaseNavigationMesh();
}

bool DynamicNavigationMesh::build() {
	releaseNavigationMesh();

	std::vector<NavGeometryInfo> geometryList;
	for (const auto& navigable : m_navigables) {
		if (!navigable.isEnabled()) {
			continue;
		}
		for (const auto& source : navigable.getSources()) {
			if (!source.vertices || source.vertexCount == 0 || source.stride == 0) {
				continue;
			}
			NavGeometryInfo info;
			info.transform = source.worldTransform;
			info.boundingBox = source.worldBounds;
			info.source = source;
			geometryList.push_back(info);
		}
	}

	if (geometryList.empty()) {
		return false;
	}

	NavBounds totalBounds;
	for (const auto& geom : geometryList) {
		totalBounds.merge(geom.boundingBox);
	}

	totalBounds.min -= m_padding;
	totalBounds.max += m_padding;

	if (!allocate(totalBounds, 0)) {
		return false;
	}

	std::vector<TileCacheData> tiles(m_maxLayers);
	unsigned int builtTiles = 0;

	for (unsigned int z = 0; z < m_numTilesZ; ++z) {
		for (unsigned int x = 0; x < m_numTilesX; ++x) {
			const int layerCount = buildTile(geometryList, static_cast<int>(x), static_cast<int>(z), tiles.data());
			for (int i = 0; i < layerCount; ++i) {
				dtCompressedTileRef tileRef = 0;
				if (dtStatusSucceed(m_tileCache->addTile(tiles[i].data, tiles[i].dataSize, DT_COMPRESSEDTILE_FREE_DATA, &tileRef))) {
					++builtTiles;
				}
				else {
					dtFree(tiles[i].data);
				}
				tiles[i].data = nullptr;
				tiles[i].dataSize = 0;
			}
		}
	}

	// Alle Tiles initial in das dtNavMesh kompilieren und Hindernisse anwenden
	for (unsigned int z = 0; z < m_numTilesZ; ++z) {
		for (unsigned int x = 0; x < m_numTilesX; ++x) {
			m_tileCache->buildNavMeshTilesAt(static_cast<int>(x), static_cast<int>(z), m_navMesh);
		}
	}

	addObstacles();
	update(0.0f);

	return builtTiles > 0;
}

int DynamicNavigationMesh::buildTile(std::vector<NavGeometryInfo>& geometryList, int x, int z, TileCacheData* tiles) {
	if (!m_tileCache || !m_navMesh) {
		return 0;
	}

	const NavBounds tileBoundingBox = getTileBoundingBox({ x, z });

	rcConfig cfg;
	std::memset(&cfg, 0, sizeof(cfg));
	cfg.cs = m_cellSize;
	cfg.ch = m_cellHeight;
	cfg.walkableSlopeAngle = m_agentMaxSlope;
	cfg.walkableHeight = static_cast<int>(std::ceil(m_agentHeight / cfg.ch));
	cfg.walkableClimb = static_cast<int>(std::floor(m_agentMaxClimb / cfg.ch));
	cfg.walkableRadius = static_cast<int>(std::ceil(m_agentRadius / cfg.cs));
	cfg.maxEdgeLen = static_cast<int>(m_edgeMaxLength / m_cellSize);
	cfg.maxSimplificationError = m_edgeMaxError;
	cfg.minRegionArea = static_cast<int>(rcSqr(m_regionMinSize));
	cfg.mergeRegionArea = static_cast<int>(rcSqr(m_regionMergeSize));
	cfg.maxVertsPerPoly = 6;
	cfg.tileSize = m_tileSize;
	cfg.borderSize = cfg.walkableRadius + 3;
	cfg.width = cfg.tileSize + cfg.borderSize * 2;
	cfg.height = cfg.tileSize + cfg.borderSize * 2;
	cfg.detailSampleDist = m_detailSampleDistance < 0.9f ? 0.0f : m_cellSize * m_detailSampleDistance;
	cfg.detailSampleMaxError = m_cellHeight * m_detailSampleMaxError;

	rcVcopy(cfg.bmin, &tileBoundingBox.min.x);
	rcVcopy(cfg.bmax, &tileBoundingBox.max.x);
	cfg.bmin[0] -= cfg.borderSize * cfg.cs;
	cfg.bmin[2] -= cfg.borderSize * cfg.cs;
	cfg.bmax[0] += cfg.borderSize * cfg.cs;
	cfg.bmax[2] += cfg.borderSize * cfg.cs;

	NavBounds expandedBox(NavVec3(cfg.bmin), NavVec3(cfg.bmax));
	DynamicNavBuildData build(m_allocator);

	unsigned int vertexCount = 0;
	for (const auto& geom : geometryList) {
		if (expandedBox.isDefined() && geom.boundingBox.isDefined()) {
			if (geom.boundingBox.max.x < expandedBox.min.x || geom.boundingBox.min.x > expandedBox.max.x ||
				geom.boundingBox.max.y < expandedBox.min.y || geom.boundingBox.min.y > expandedBox.max.y ||
				geom.boundingBox.max.z < expandedBox.min.z || geom.boundingBox.min.z > expandedBox.max.z) {
				continue;
			}
		}
		addTriMeshGeometry(&build, geom.source, vertexCount);
	}

	if (build.vertices.empty() || build.indices.empty()) {
		return 0;
	}

	build.heightField = rcAllocHeightfield();
	if (!build.heightField) {
		return 0;
	}

	if (!rcCreateHeightfield(build.ctx, *build.heightField, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) {
		return 0;
	}

	const int numTriangles = static_cast<int>(build.indices.size()) / 3;
	std::vector<unsigned char> triAreas(numTriangles, 0);

	rcMarkWalkableTriangles(
		build.ctx,
		cfg.walkableSlopeAngle,
		&build.vertices[0].x,
		static_cast<int>(build.vertices.size()),
		reinterpret_cast<const int*>(build.indices.data()),
		numTriangles,
		triAreas.data()
	);

	rcRasterizeTriangles(
		build.ctx,
		&build.vertices[0].x,
		static_cast<int>(build.vertices.size()),
		reinterpret_cast<const int*>(build.indices.data()),
		triAreas.data(),
		numTriangles,
		*build.heightField,
		cfg.walkableClimb
	);

	rcFilterLowHangingWalkableObstacles(build.ctx, cfg.walkableClimb, *build.heightField);
	rcFilterLedgeSpans(build.ctx, cfg.walkableHeight, cfg.walkableClimb, *build.heightField);
	rcFilterWalkableLowHeightSpans(build.ctx, cfg.walkableHeight, *build.heightField);

	build.compactHeightField = rcAllocCompactHeightfield();
	if (!build.compactHeightField) {
		return 0;
	}

	if (!rcBuildCompactHeightfield(build.ctx, cfg.walkableHeight, cfg.walkableClimb, *build.heightField, *build.compactHeightField)) {
		return 0;
	}

	if (!rcErodeWalkableArea(build.ctx, cfg.walkableRadius, *build.compactHeightField)) {
		return 0;
	}

	// Custom NavAreas anwenden
	for (const auto& area : m_navAreas) {
		const NavBounds areaBox = area.getBoundingBox();
		if (!areaBox.isDefined()) {
			continue;
		}
		if (areaBox.max.x < expandedBox.min.x || areaBox.min.x > expandedBox.max.x ||
			areaBox.max.y < expandedBox.min.y || areaBox.min.y > expandedBox.max.y ||
			areaBox.max.z < expandedBox.min.z || areaBox.min.z > expandedBox.max.z) {
			continue;
		}
		rcMarkBoxArea(build.ctx, &areaBox.min.x, &areaBox.max.x, area.getAreaID(), *build.compactHeightField);
	}

	// Custom NavPolygons anwenden
	for (const auto& poly : m_navPolygons) {
		const NavBounds polyBox = poly.getBoundingBox();
		const auto& verts = poly.getVerts();
		if (verts.size() < 3 || !polyBox.isDefined()) {
			continue;
		}
		if (polyBox.max.x < expandedBox.min.x || polyBox.min.x > expandedBox.max.x ||
			polyBox.max.y < expandedBox.min.y || polyBox.min.y > expandedBox.max.y ||
			polyBox.max.z < expandedBox.min.z || polyBox.min.z > expandedBox.max.z) {
			continue;
		}
		rcMarkConvexPolyArea(
			build.ctx,
			&verts[0].x,
			static_cast<int>(verts.size()),
			polyBox.min.y,
			polyBox.max.y,
			poly.getAreaID(),
			*build.compactHeightField
		);
	}

	build.heightFieldLayers = rcAllocHeightfieldLayerSet();
	if (!build.heightFieldLayers) {
		return 0;
	}

	if (!rcBuildHeightfieldLayers(build.ctx, *build.compactHeightField, cfg.borderSize, cfg.walkableHeight, *build.heightFieldLayers)) {
		return 0;
	}

	int numTiles = 0;
	const int layerCount = std::min(build.heightFieldLayers->nlayers, static_cast<int>(m_maxLayers));

	for (int i = 0; i < layerCount; ++i) {
		TileCacheData* tile = &tiles[numTiles];
		const rcHeightfieldLayer* layer = &build.heightFieldLayers->layers[i];

		dtTileCacheLayerHeader header;
		std::memset(&header, 0, sizeof(header));
		header.magic = DT_TILECACHE_MAGIC;
		header.version = DT_TILECACHE_VERSION;
		header.tx = x;
		header.ty = z;
		header.tlayer = i;
		rcVcopy(header.bmin, layer->bmin);
		rcVcopy(header.bmax, layer->bmax);
		header.width = static_cast<unsigned short>(layer->width);
		header.height = static_cast<unsigned short>(layer->height);
		header.minx = static_cast<unsigned short>(layer->minx);
		header.maxx = static_cast<unsigned short>(layer->maxx);
		header.miny = static_cast<unsigned short>(layer->miny);
		header.maxy = static_cast<unsigned short>(layer->maxy);
		header.hmin = static_cast<unsigned short>(layer->hmin);
		header.hmax = static_cast<unsigned short>(layer->hmax);

		if (dtStatusFailed(dtBuildTileCacheLayer(
			m_compressor,
			&header,
			layer->heights,
			layer->areas,
			layer->cons,
			&tile->data,
			&tile->dataSize))) {
			break;
		}

		++numTiles;
	}

	return numTiles;
}

bool DynamicNavigationMesh::removeTile(const std::array<int, 2>& tile) {
	if (!m_navMesh) {
		return false;
	}

	const dtTileRef tileRef = m_navMesh->getTileRefAt(tile[0], tile[1], 0);
	if (!tileRef) {
		return false;
	}

	return dtStatusSucceed(m_navMesh->removeTile(tileRef, nullptr, nullptr));
}

bool DynamicNavigationMesh::addTile(const std::vector<unsigned char>& tileData) {
	return readTiles(tileData);
}

bool DynamicNavigationMesh::addTile(int x, int z) {
	const int index = z * static_cast<int>(m_numTilesX) + x;
	if (index < 0 || index >= static_cast<int>(m_tileData.size()) || m_tileData[index].empty()) {
		return false;
	}
	return readTiles(m_tileData[index]);
}

std::vector<unsigned char> DynamicNavigationMesh::getTileData(const std::array<int, 2>& tile) const {
	std::vector<unsigned char> ret;
	writeTiles(ret, tile[0], tile[1]);
	return ret;
}

std::vector<unsigned char> DynamicNavigationMesh::getTileData(int x, int z) {
	std::vector<unsigned char> ret;
	writeTiles(ret, x, z);
	return ret;
}

void DynamicNavigationMesh::writeTiles(std::vector<unsigned char>& dest, int x, int z) const {
	if (!m_tileCache) {
		return;
	}

	const int maxTiles = static_cast<int>(m_maxLayers);
	std::vector<dtCompressedTileRef> tiles(maxTiles);
	const int numTiles = m_tileCache->getTilesAt(x, z, tiles.data(), maxTiles);

	size_t totalSize = sizeof(int);
	for (int i = 0; i < numTiles; ++i) {
		const dtCompressedTile* tile = m_tileCache->getTileByRef(tiles[i]);
		if (tile && tile->header) {
			totalSize += sizeof(int) + static_cast<size_t>(tile->dataSize);
		}
	}

	dest.resize(totalSize);
	unsigned char* ptr = dest.data();

	std::memcpy(ptr, &numTiles, sizeof(int));
	ptr += sizeof(int);

	for (int i = 0; i < numTiles; ++i) {
		const dtCompressedTile* tile = m_tileCache->getTileByRef(tiles[i]);
		if (tile && tile->header) {
			std::memcpy(ptr, &tile->dataSize, sizeof(int));
			ptr += sizeof(int);
			std::memcpy(ptr, tile->data, static_cast<size_t>(tile->dataSize));
			ptr += static_cast<size_t>(tile->dataSize);
		}
	}
}

bool DynamicNavigationMesh::readTiles(const std::vector<unsigned char>& source) {
	if (!m_tileCache || !m_navMesh || source.size() < sizeof(int)) {
		return false;
	}

	const unsigned char* ptr = source.data();
	int numTiles = 0;
	std::memcpy(&numTiles, ptr, sizeof(int));
	ptr += sizeof(int);

	int tx = 0;
	int tz = 0;

	for (int i = 0; i < numTiles; ++i) {
		int dataSize = 0;
		std::memcpy(&dataSize, ptr, sizeof(int));
		ptr += sizeof(int);

		if (dataSize <= 0) {
			continue;
		}

		unsigned char* data = static_cast<unsigned char*>(dtAlloc(dataSize, DT_ALLOC_PERM));
		if (!data) {
			return false;
		}

		std::memcpy(data, ptr, static_cast<size_t>(dataSize));
		ptr += static_cast<size_t>(dataSize);

		dtCompressedTileRef tileRef = 0;
		if (dtStatusSucceed(m_tileCache->addTile(data, dataSize, DT_COMPRESSEDTILE_FREE_DATA, &tileRef))) {
			const dtCompressedTile* tile = m_tileCache->getTileByRef(tileRef);
			if (tile && tile->header) {
				tx = tile->header->tx;
				tz = tile->header->ty;
				for (Obstacle* obstacle : m_obstacles) {
					if (obstacle) {
						obstacle->OnTileAdded({ tx, tz });
					}
				}
			}
		}
		else {
			dtFree(data);
		}
	}

	if (numTiles > 0) {
		m_tileCache->buildNavMeshTilesAt(tx, tz, m_navMesh);
	}

	return true;
}

void DynamicNavigationMesh::update(float dt) {
	if (!m_tileCache || !m_navMesh) {
		return;
	}

	bool upToDate = false;
	m_tileCache->update(dt, m_navMesh, &upToDate);

	if (m_crowdManager && m_crowdManager->isInitialized()) {
		for (CrowdAgent* agent : m_agentsToReset) {
			if (agent && agent->hasRequestedTarget() && agent->getRequestedTargetType() == CA_REQUESTEDTARGET_POSITION) {
				agent->setTargetPosition(agent->getTargetPosition());
			}
		}
		m_agentsToReset.clear();
	}
}

void DynamicNavigationMesh::wait() {
	if (!m_tileCache || !m_navMesh) {
		return;
	}

	bool upToDate = false;
	while (!upToDate) {
		m_tileCache->update(0.0f, m_navMesh, &upToDate);
	}
}

void DynamicNavigationMesh::addObstacle(Obstacle* obstacle, bool force) {
	if (!obstacle) {
		return;
	}

	obstacle->setOwnerMesh(this);
	if (std::find(m_obstacles.begin(), m_obstacles.end(), obstacle) == m_obstacles.end()) {
		m_obstacles.push_back(obstacle);
	}

	if (!m_tileCache || !obstacle->isEnabled()) {
		return;
	}

	if (obstacle->m_obstacleId == 0) {
		dtObstacleRef ref = 0;
		const NavVec3& pos = obstacle->getPosition();
		if (dtStatusSucceed(m_tileCache->addObstacle(&pos.x, obstacle->getRadius(), obstacle->getHeight(), &ref))) {
			obstacle->m_obstacleId = static_cast<unsigned int>(ref);
			if (force) {
				wait();
			}
		}
	}
}

void DynamicNavigationMesh::obstacleChanged(Obstacle* obstacle) {
	if (!obstacle || !m_tileCache) {
		return;
	}

	if (obstacle->m_obstacleId > 0) {
		m_tileCache->removeObstacle(static_cast<dtObstacleRef>(obstacle->m_obstacleId));
		obstacle->m_obstacleId = 0;
	}

	if (obstacle->isEnabled()) {
		dtObstacleRef ref = 0;
		const NavVec3& pos = obstacle->getPosition();
		if (dtStatusSucceed(m_tileCache->addObstacle(&pos.x, obstacle->getRadius(), obstacle->getHeight(), &ref))) {
			obstacle->m_obstacleId = static_cast<unsigned int>(ref);
		}
	}
}

void DynamicNavigationMesh::removeObstacle(Obstacle* obstacle, bool force) {
	if (!obstacle) {
		return;
	}

	if (m_tileCache && obstacle->m_obstacleId > 0) {
		m_tileCache->removeObstacle(static_cast<dtObstacleRef>(obstacle->m_obstacleId));
		obstacle->m_obstacleId = 0;
		if (force) {
			wait();
		}
	}

	auto it = std::find(m_obstacles.begin(), m_obstacles.end(), obstacle);
	if (it != m_obstacles.end()) {
		m_obstacles.erase(it);
	}
	obstacle->setOwnerMesh(nullptr);
}

void DynamicNavigationMesh::addObstacles() {
	for (Obstacle* obstacle : m_obstacles) {
		if (obstacle && obstacle->isEnabled() && obstacle->m_obstacleId == 0) {
			dtObstacleRef ref = 0;
			const NavVec3& pos = obstacle->getPosition();
			if (dtStatusSucceed(m_tileCache->addObstacle(&pos.x, obstacle->getRadius(), obstacle->getHeight(), &ref))) {
				obstacle->m_obstacleId = static_cast<unsigned int>(ref);
			}
		}
	}
}

void DynamicNavigationMesh::removeObstacles() {
	if (!m_tileCache) {
		return;
	}

	for (Obstacle* obstacle : m_obstacles) {
		if (obstacle && obstacle->m_obstacleId > 0) {
			m_tileCache->removeObstacle(static_cast<dtObstacleRef>(obstacle->m_obstacleId));
			obstacle->m_obstacleId = 0;
		}
	}
}

void DynamicNavigationMesh::initObstacles() {
	for (Obstacle* obstacle : m_obstacles) {
		if (obstacle) {
			obstacle->m_obstacleId = 0;
			obstacle->setOwnerMesh(this);
		}
	}
}

bool DynamicNavigationMesh::isObstacleInTile(Obstacle* obstacle, const std::array<int, 2>& tile) const {
	if (!obstacle) {
		return false;
	}
	const NavBounds tileBox = getTileBoundingBox(tile);
	return tileBox.distance(obstacle->getPosition()) <= obstacle->getRadius();
}

const std::vector<CrowdAgent*>& DynamicNavigationMesh::getAgentsToReset() const {
	return m_agentsToReset;
}

std::vector<CrowdAgent*>& DynamicNavigationMesh::agentsToReset() {
	return m_agentsToReset;
}

void DynamicNavigationMesh::setCrowdManager(CrowdManager* crowdManager) {
	m_crowdManager = crowdManager;
}

void DynamicNavigationMesh::setDrawObstacles(bool enable) {
	m_drawObstacles = enable;
}

bool DynamicNavigationMesh::getDrawObstacles() const {
	return m_drawObstacles;
}

void DynamicNavigationMesh::OnRenderDebug() {
	NavigationMesh::OnRenderDebug();

	if (m_drawObstacles) {
		for (Obstacle* obstacle : m_obstacles) {
			if (obstacle && obstacle->isEnabled()) {
				obstacle->OnRenderDebug();
			}
		}
	}
}