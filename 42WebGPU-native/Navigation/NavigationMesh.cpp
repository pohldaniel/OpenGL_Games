#include <cstring>
#include <cmath>
#include <algorithm>
#include <random>

#include <DetourCommon.h>
#include <WebGPU/WgpDebugRenderer.h>

#include "NavigationMesh.h"

static const int DEFAULT_TILE_SIZE = 16;
static const float DEFAULT_CELL_SIZE = 0.3f;
static const float DEFAULT_CELL_HEIGHT = 0.2f;
static const float DEFAULT_AGENT_HEIGHT = 2.0f;
static const float DEFAULT_AGENT_RADIUS = 0.6f;
static const float DEFAULT_AGENT_MAX_CLIMB = 0.9f;
static const float DEFAULT_AGENT_MAX_SLOPE = 45.0f;
static const float DEFAULT_REGION_MIN_SIZE = 8.0f;
static const float DEFAULT_REGION_MERGE_SIZE = 20.0f;
static const float DEFAULT_EDGE_MAX_LENGTH = 12.0f;
static const float DEFAULT_EDGE_MAX_ERROR = 1.3f;
static const float DEFAULT_DETAIL_SAMPLE_DISTANCE = 6.0f;
static const float DEFAULT_DETAIL_SAMPLE_MAX_ERROR = 1.0f;

static const int MAX_POLYS = 2048;

NavigationMesh::NavigationMesh() :
	m_navMesh(nullptr),
	m_navMeshQuery(nullptr),
	m_queryFilter(new dtQueryFilter()),
	m_pathData(new FindPathData()),
	m_tileSize(DEFAULT_TILE_SIZE),
	m_cellSize(DEFAULT_CELL_SIZE),
	m_cellHeight(DEFAULT_CELL_HEIGHT),
	m_agentHeight(DEFAULT_AGENT_HEIGHT),
	m_agentRadius(DEFAULT_AGENT_RADIUS),
	m_agentMaxClimb(DEFAULT_AGENT_MAX_CLIMB),
	m_agentMaxSlope(DEFAULT_AGENT_MAX_SLOPE),
	m_regionMinSize(DEFAULT_REGION_MIN_SIZE),
	m_regionMergeSize(DEFAULT_REGION_MERGE_SIZE),
	m_edgeMaxLength(DEFAULT_EDGE_MAX_LENGTH),
	m_edgeMaxError(DEFAULT_EDGE_MAX_ERROR),
	m_detailSampleDistance(DEFAULT_DETAIL_SAMPLE_DISTANCE),
	m_detailSampleMaxError(DEFAULT_DETAIL_SAMPLE_MAX_ERROR),
	m_padding(1.0f, 1.0f, 1.0f),
	m_numTilesX(0),
	m_numTilesZ(0),
	m_partitionType(NAVMESH_PARTITION_WATERSHED),
	m_keepInterResults(false),
	m_internalEdgeRemove(false),
	m_drawOffMeshConnections(false),
	m_drawNavAreas(false),
	m_drawNavPolygons(false) {
}

NavigationMesh::~NavigationMesh() {
	releaseNavigationMesh();
	delete m_queryFilter;
	m_queryFilter = nullptr;

	delete m_pathData;
	m_pathData = nullptr;
}

void NavigationMesh::addNavigable(const Navigable& navigable) {
	m_navigables.push_back(navigable);
}

void NavigationMesh::clearNavigables() {
	m_navigables.clear();
}

void NavigationMesh::addOffMeshConnection(const OffMeshConnection& connection) {
	m_offMeshConnections.push_back(connection);
}

void NavigationMesh::clearOffMeshConnections() {
	m_offMeshConnections.clear();
}

void NavigationMesh::addNavArea(const NavArea& area) {
	m_navAreas.push_back(area);
}

void NavigationMesh::clearNavAreas() {
	m_navAreas.clear();
}

void NavigationMesh::addNavPolygon(const NavPolygon& polygon) {
	m_navPolygons.push_back(polygon);
}

void NavigationMesh::clearNavPolygons() {
	m_navPolygons.clear();
}

bool NavigationMesh::allocate(const NavBounds& boundingBox, unsigned int maxTiles) {
	releaseNavigationMesh();

	if (!boundingBox.isDefined()) {
		return false;
	}

	m_boundingBox = boundingBox;
	const float tileEdgeLength = m_tileSize * m_cellSize;
	m_numTilesX = static_cast<unsigned int>(std::ceil((m_boundingBox.max.x - m_boundingBox.min.x) / tileEdgeLength));
	m_numTilesZ = static_cast<unsigned int>(std::ceil((m_boundingBox.max.z - m_boundingBox.min.z) / tileEdgeLength));

	unsigned int tileBits = NavLogBaseTwo(NavNextPowerOfTwo(m_numTilesX * m_numTilesZ));
	if (tileBits > 14) {
		tileBits = 14;
	}
	unsigned int polyBits = 22 - tileBits;
	maxTiles = 1u << tileBits;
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

	return initializeQuery();
}

bool NavigationMesh::build() {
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

	return buildTiles(geometryList, { 0, 0 }, { static_cast<int>(m_numTilesX) - 1, static_cast<int>(m_numTilesZ) - 1 }) > 0;
}

bool NavigationMesh::build(const NavBounds& boundingBox) {
	releaseNavigationMesh();

	if (!boundingBox.isDefined()) {
		return false;
	}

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

	NavBounds paddedBounds = boundingBox;
	paddedBounds.min -= m_padding;
	paddedBounds.max += m_padding;

	if (!allocate(paddedBounds, 0)) {
		return false;
	}

	return buildTiles(geometryList, { 0, 0 }, { static_cast<int>(m_numTilesX) - 1, static_cast<int>(m_numTilesZ) - 1 }) > 0;
}

bool NavigationMesh::build(const std::array<int, 2>& from, const std::array<int, 2>& to) {
	if (!m_navMesh) {
		return false;
	}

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

	return buildTiles(geometryList, from, to) > 0;
}

unsigned int NavigationMesh::buildTiles(std::vector<NavGeometryInfo>& geometryList, const std::array<int, 2>& from, const std::array<int, 2>& to) {
	unsigned int builtTiles = 0;

	const int minX = std::max(0, std::min(from[0], to[0]));
	const int maxX = std::min(static_cast<int>(m_numTilesX) - 1, std::max(from[0], to[0]));
	const int minZ = std::max(0, std::min(from[1], to[1]));
	const int maxZ = std::min(static_cast<int>(m_numTilesZ) - 1, std::max(from[1], to[1]));

	for (int z = minZ; z <= maxZ; ++z) {
		for (int x = minX; x <= maxX; ++x) {
			if (buildTile(geometryList, x, z)) {
				++builtTiles;
			}
		}
	}

	return builtTiles;
}

void NavigationMesh::addTriMeshGeometry(NavBuildData* build, const NavMeshSource& source, unsigned int& vertexCount) {
	if (!source.vertices || source.vertexCount == 0 || source.stride == 0) {
		return;
	}

	build->vertices.reserve(build->vertices.size() + source.vertexCount);
	for (unsigned int k = 0u; k < source.vertexCount; ++k) {
		const unsigned int offset = k * source.stride;
		const NavVec3 pos(source.vertices[offset], source.vertices[offset + 1u], source.vertices[offset + 2u]);
		build->vertices.push_back(source.worldTransform ^ pos);
	}

	if (source.indices && source.indexCount > 0) {
		build->indices.reserve(build->indices.size() + source.indexCount);
		for (unsigned int k = 0u; k < source.indexCount; ++k) {
			build->indices.push_back(source.indices[k] + vertexCount);
		}
	}
	else {
		// Fallback falls kein Indexbuffer genutzt wird (Triangle List)
		build->indices.reserve(build->indices.size() + source.vertexCount);
		for (unsigned int k = 0u; k < source.vertexCount; ++k) {
			build->indices.push_back(k + vertexCount);
		}
	}

	vertexCount += source.vertexCount;
}

bool NavigationMesh::buildTile(std::vector<NavGeometryInfo>& geometryList, int x, int z) {
	if (!m_navMesh) {
		return false;
	}

	m_navMesh->removeTile(m_navMesh->getTileRefAt(x, z, 0), nullptr, nullptr);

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
	NavBuildData build;

	unsigned int vertexCount = 0;
	for (const auto& geom : geometryList) {
		if (expandedBox.isDefined() && geom.boundingBox.isDefined()) {
			// AABB-Overlap-Check auf XZ-Ebene + Y
			if (geom.boundingBox.max.x < expandedBox.min.x || geom.boundingBox.min.x > expandedBox.max.x ||
				geom.boundingBox.max.y < expandedBox.min.y || geom.boundingBox.min.y > expandedBox.max.y ||
				geom.boundingBox.max.z < expandedBox.min.z || geom.boundingBox.min.z > expandedBox.max.z) {
				continue;
			}
		}
		addTriMeshGeometry(&build, geom.source, vertexCount);
	}

	if (build.vertices.empty() || build.indices.empty()) {
		return true;
	}

	build.heightField = rcAllocHeightfield();
	if (!build.heightField) {
		return false;
	}

	if (!rcCreateHeightfield(build.ctx, *build.heightField, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) {
		return false;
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
		return false;
	}

	if (!rcBuildCompactHeightfield(build.ctx, cfg.walkableHeight, cfg.walkableClimb, *build.heightField, *build.compactHeightField)) {
		return false;
	}

	if (!rcErodeWalkableArea(build.ctx, cfg.walkableRadius, *build.compactHeightField)) {
		return false;
	}

	// Custom NavAreas (Box-Bereiche) anwenden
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

	if (m_partitionType == NAVMESH_PARTITION_WATERSHED) {
		if (!rcBuildDistanceField(build.ctx, *build.compactHeightField)) {
			return false;
		}
		if (!rcBuildRegions(build.ctx, *build.compactHeightField, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea)) {
			return false;
		}
	}
	else {
		if (!rcBuildRegionsMonotone(build.ctx, *build.compactHeightField, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea)) {
			return false;
		}
	}

	rcContourSet* contourSet = rcAllocContourSet();
	if (!contourSet) {
		return false;
	}

	if (!rcBuildContours(build.ctx, *build.compactHeightField, cfg.maxSimplificationError, cfg.maxEdgeLen, *contourSet)) {
		rcFreeContourSet(contourSet);
		return false;
	}

	rcPolyMesh* polyMesh = rcAllocPolyMesh();
	if (!polyMesh) {
		rcFreeContourSet(contourSet);
		return false;
	}

	if (!rcBuildPolyMesh(build.ctx, *contourSet, cfg.maxVertsPerPoly, *polyMesh)) {
		rcFreePolyMesh(polyMesh);
		rcFreeContourSet(contourSet);
		return false;
	}

	rcPolyMeshDetail* polyMeshDetail = rcAllocPolyMeshDetail();
	if (!polyMeshDetail) {
		rcFreePolyMesh(polyMesh);
		rcFreeContourSet(contourSet);
		return false;
	}

	if (!rcBuildPolyMeshDetail(build.ctx, *polyMesh, *build.compactHeightField, cfg.detailSampleDist, cfg.detailSampleMaxError, *polyMeshDetail)) {
		rcFreePolyMeshDetail(polyMeshDetail);
		rcFreePolyMesh(polyMesh);
		rcFreeContourSet(contourSet);
		return false;
	}

	// OffMeshConnections im Tile sammeln
	for (const auto& conn : m_offMeshConnections) {
		const NavVec3& start = conn.getStartPosition();
		const NavVec3& end = conn.getEndPosition();
		if (tileBoundingBox.isInside(start) || tileBoundingBox.isInside(end)) {
			build.offMeshVertices.push_back(start);
			build.offMeshVertices.push_back(end);
			build.offMeshRadii.push_back(conn.getRadius());
			build.offMeshFlags.push_back(conn.getMask());
			build.offMeshAreas.push_back(conn.getAreaID());
			build.offMeshDir.push_back(conn.isBidirectional() ? DT_OFFMESH_CON_BIDIR : 0);
		}
	}

	// Polygon-Flags setzen (Standard-Flag 1 für alle begehbaren Polygone)
	for (int i = 0; i < polyMesh->npolys; ++i) {
		if (polyMesh->areas[i] != RC_NULL_AREA) {
			polyMesh->flags[i] = 1;
		}
	}

	dtNavMeshCreateParams params;
	std::memset(&params, 0, sizeof(params));
	params.verts = polyMesh->verts;
	params.vertCount = polyMesh->nverts;
	params.polys = polyMesh->polys;
	params.polyAreas = polyMesh->areas;
	params.polyFlags = polyMesh->flags;
	params.polyCount = polyMesh->npolys;
	params.nvp = polyMesh->nvp;
	params.detailMeshes = polyMeshDetail->meshes;
	params.detailVerts = polyMeshDetail->verts;
	params.detailVertsCount = polyMeshDetail->nverts;
	params.detailTris = polyMeshDetail->tris;
	params.detailTriCount = polyMeshDetail->ntris;
	params.offMeshConVerts = build.offMeshVertices.empty() ? nullptr : &build.offMeshVertices[0].x;
	params.offMeshConRad = build.offMeshRadii.data();
	params.offMeshConFlags = build.offMeshFlags.data();
	params.offMeshConAreas = build.offMeshAreas.data();
	params.offMeshConDir = build.offMeshDir.data();
	params.offMeshConCount = static_cast<int>(build.offMeshRadii.size());
	params.walkableHeight = m_agentHeight;
	params.walkableRadius = m_agentRadius;
	params.walkableClimb = m_agentMaxClimb;
	params.tileX = x;
	params.tileY = z;
	params.tileLayer = 0;
	rcVcopy(params.bmin, polyMesh->bmin);
	rcVcopy(params.bmax, polyMesh->bmax);
	params.cs = cfg.cs;
	params.ch = cfg.ch;
	params.buildBvTree = true;

	unsigned char* navData = nullptr;
	int navDataSize = 0;
	if (!dtCreateNavMeshData(&params, &navData, &navDataSize)) {
		rcFreePolyMeshDetail(polyMeshDetail);
		rcFreePolyMesh(polyMesh);
		rcFreeContourSet(contourSet);
		return false;
	}

	if (dtStatusFailed(m_navMesh->addTile(navData, navDataSize, DT_TILE_FREE_DATA, 0, nullptr))) {
		dtFree(navData);
		rcFreePolyMeshDetail(polyMeshDetail);
		rcFreePolyMesh(polyMesh);
		rcFreeContourSet(contourSet);
		return false;
	}

	rcFreePolyMeshDetail(polyMeshDetail);
	rcFreePolyMesh(polyMesh);
	rcFreeContourSet(contourSet);

	return true;
}

std::vector<unsigned char> NavigationMesh::getTileData(const std::array<int, 2>& tile) const {
	std::vector<unsigned char> ret;
	writeTile(ret, tile[0], tile[1]);
	return ret;
}

bool NavigationMesh::addTile(const std::vector<unsigned char>& tileData) {
	return readTile(tileData, false);
}

bool NavigationMesh::removeTile(const std::array<int, 2>& tile) {
	if (!m_navMesh) {
		return false;
	}

	const dtTileRef tileRef = m_navMesh->getTileRefAt(tile[0], tile[1], 0);
	if (!tileRef) {
		return false;
	}

	return dtStatusSucceed(m_navMesh->removeTile(tileRef, nullptr, nullptr));
}

void NavigationMesh::removeAllTiles() {
	if (!m_navMesh) {
		return;
	}

	const dtNavMesh* navMesh = m_navMesh;
	for (int i = 0; i < navMesh->getMaxTiles(); ++i) {
		const dtMeshTile* tile = navMesh->getTile(i);
		if (tile && tile->header) {
			m_navMesh->removeTile(m_navMesh->getTileRef(tile), nullptr, nullptr);
		}
	}
}

bool NavigationMesh::hasTile(const std::array<int, 2>& tile) const {
	if (!m_navMesh) {
		return false;
	}

	return m_navMesh->getTileAt(tile[0], tile[1], 0) != nullptr;
}

NavBounds NavigationMesh::getTileBoundingBox(const std::array<int, 2>& tile) const {
	const float tileEdgeLength = static_cast<float>(m_tileSize) * m_cellSize;
	NavBounds ret;
	ret.min = NavVec3(
		m_boundingBox.min.x + tileEdgeLength * static_cast<float>(tile[0]),
		m_boundingBox.min.y,
		m_boundingBox.min.z + tileEdgeLength * static_cast<float>(tile[1])
	);
	ret.max = NavVec3(
		m_boundingBox.min.x + tileEdgeLength * static_cast<float>(tile[0] + 1),
		m_boundingBox.max.y,
		m_boundingBox.min.z + tileEdgeLength * static_cast<float>(tile[1] + 1)
	);
	return ret;
}

std::array<int, 2> NavigationMesh::getTileIndex(const NavVec3& position) const {
	const float tileEdgeLength = static_cast<float>(m_tileSize) * m_cellSize;
	const NavVec3 localPosition = position - m_boundingBox.min;
	return {
		static_cast<int>(std::floor(localPosition.x / tileEdgeLength)),
		static_cast<int>(std::floor(localPosition.z / tileEdgeLength))
	};
}

bool NavigationMesh::writeTile(std::vector<unsigned char>& dest, int x, int z) const {
	if (!m_navMesh) {
		return false;
	}

	const dtNavMesh* navMesh = m_navMesh;
	const dtMeshTile* tile = navMesh->getTileAt(x, z, 0);
	if (!tile) {
		return false;
	}

	const size_t dataSize = sizeof(dtTileRef) + sizeof(int) + static_cast<size_t>(tile->dataSize);
	dest.resize(dataSize);

	unsigned char* ptr = dest.data();
	const dtTileRef tileRef = navMesh->getTileRef(tile);

	std::memcpy(ptr, &tileRef, sizeof(dtTileRef));
	ptr += sizeof(dtTileRef);

	std::memcpy(ptr, &tile->dataSize, sizeof(int));
	ptr += sizeof(int);

	std::memcpy(ptr, tile->data, static_cast<size_t>(tile->dataSize));

	return true;
}

bool NavigationMesh::readTile(const std::vector<unsigned char>& data, bool silent) {
	if (!m_navMesh || data.size() < sizeof(dtTileRef) + sizeof(int)) {
		return false;
	}

	const unsigned char* ptr = data.data();
	dtTileRef tileRef = 0;
	int navDataSize = 0;

	std::memcpy(&tileRef, ptr, sizeof(dtTileRef));
	ptr += sizeof(dtTileRef);

	std::memcpy(&navDataSize, ptr, sizeof(int));
	ptr += sizeof(int);

	if (navDataSize <= 0 || data.size() < sizeof(dtTileRef) + sizeof(int) + static_cast<size_t>(navDataSize)) {
		return false;
	}

	unsigned char* navData = static_cast<unsigned char*>(dtAlloc(navDataSize, DT_ALLOC_PERM));
	if (!navData) {
		return false;
	}

	std::memcpy(navData, ptr, static_cast<size_t>(navDataSize));

	if (dtStatusFailed(m_navMesh->addTile(navData, navDataSize, DT_TILE_FREE_DATA, tileRef, nullptr))) {
		dtFree(navData);
		return false;
	}

	return true;
}

bool NavigationMesh::initializeQuery() {
	if (!m_navMesh) {
		return false;
	}

	if (m_navMeshQuery) {
		dtFreeNavMeshQuery(m_navMeshQuery);
		m_navMeshQuery = nullptr;
	}

	m_navMeshQuery = dtAllocNavMeshQuery();
	if (!m_navMeshQuery) {
		return false;
	}

	if (dtStatusFailed(m_navMeshQuery->init(m_navMesh, MAX_POLYS))) {
		dtFreeNavMeshQuery(m_navMeshQuery);
		m_navMeshQuery = nullptr;
		return false;
	}

	return true;
}

void NavigationMesh::releaseNavigationMesh() {
	if (m_navMeshQuery) {
		dtFreeNavMeshQuery(m_navMeshQuery);
		m_navMeshQuery = nullptr;
	}

	if (m_navMesh) {
		dtFreeNavMesh(m_navMesh);
		m_navMesh = nullptr;
	}

	m_numTilesX = 0;
	m_numTilesZ = 0;
	m_boundingBox.clear();
}

NavVec3 NavigationMesh::findNearestPoint(const NavVec3& point, const NavVec3& extents, const dtQueryFilter* filter, dtPolyRef* nearestRef) {
	if (!m_navMeshQuery) {
		return point;
	}

	dtPolyRef polyRef = 0;
	NavVec3 nearestPoint;
	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;

	if (dtStatusFailed(m_navMeshQuery->findNearestPoly(&point.x, &extents.x, activeFilter, &polyRef, &nearestPoint.x))) {
		return point;
	}

	if (nearestRef) {
		*nearestRef = polyRef;
	}

	return polyRef ? nearestPoint : point;
}

NavVec3 NavigationMesh::moveAlongSurface(const NavVec3& start, const NavVec3& end, const NavVec3& extents, int maxVisited, const dtQueryFilter* filter) {
	if (!m_navMeshQuery) {
		return end;
	}

	dtPolyRef startRef = 0;
	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;

	m_navMeshQuery->findNearestPoly(&start.x, &extents.x, activeFilter, &startRef, nullptr);
	if (!startRef) {
		return end;
	}

	NavVec3 resultPos;
	int visitedCount = 0;
	std::vector<dtPolyRef> visited(std::max(1, maxVisited));

	if (dtStatusFailed(m_navMeshQuery->moveAlongSurface(startRef, &start.x, &end.x, activeFilter, &resultPos.x, visited.data(), &visitedCount, maxVisited))) {
		return end;
	}

	return resultPos;
}

void NavigationMesh::findPath(std::vector<NavVec3>& dest, const NavVec3& start, const NavVec3& end, const NavVec3& extents, const dtQueryFilter* filter) {
	dest.clear();
	if (!m_navMeshQuery) {
		return;
	}

	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;
	dtPolyRef startRef = 0;
	dtPolyRef endRef = 0;
	NavVec3 startPos;
	NavVec3 endPos;

	m_navMeshQuery->findNearestPoly(&start.x, &extents.x, activeFilter, &startRef, &startPos.x);
	m_navMeshQuery->findNearestPoly(&end.x, &extents.x, activeFilter, &endRef, &endPos.x);

	if (!startRef || !endRef) {
		return;
	}

	int numPolys = 0;
	m_navMeshQuery->findPath(startRef, endRef, &startPos.x, &endPos.x, activeFilter, m_pathData->pathPolys, &numPolys, MAX_POLYS);

	if (numPolys <= 0) {
		return;
	}

	NavVec3 actualEndPos = endPos;
	if (m_pathData->pathPolys[numPolys - 1] != endRef) {
		m_navMeshQuery->closestPointOnPoly(m_pathData->pathPolys[numPolys - 1], &endPos.x, &actualEndPos.x, nullptr);
	}

	int numPathPoints = 0;
	m_navMeshQuery->findStraightPath(
		&startPos.x,
		&actualEndPos.x,
		m_pathData->pathPolys,
		numPolys,
		m_pathData->pathPoints,
		m_pathData->pathFlags,
		m_pathData->smoothPolys,
		&numPathPoints,
		MAX_POLYS
	);

	dest.reserve(numPathPoints);
	for (int i = 0; i < numPathPoints; ++i) {
		dest.emplace_back(
			m_pathData->pathPoints[i * 3],
			m_pathData->pathPoints[i * 3 + 1],
			m_pathData->pathPoints[i * 3 + 2]
		);
	}
}

void NavigationMesh::findPath(std::vector<NavigationPathPoint>& dest, const NavVec3& start, const NavVec3& end, const NavVec3& extents, const dtQueryFilter* filter) {
	dest.clear();
	if (!m_navMeshQuery) {
		return;
	}

	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;
	dtPolyRef startRef = 0;
	dtPolyRef endRef = 0;
	NavVec3 startPos;
	NavVec3 endPos;

	m_navMeshQuery->findNearestPoly(&start.x, &extents.x, activeFilter, &startRef, &startPos.x);
	m_navMeshQuery->findNearestPoly(&end.x, &extents.x, activeFilter, &endRef, &endPos.x);

	if (!startRef || !endRef) {
		return;
	}

	int numPolys = 0;
	m_navMeshQuery->findPath(startRef, endRef, &startPos.x, &endPos.x, activeFilter, m_pathData->pathPolys, &numPolys, MAX_POLYS);

	if (numPolys <= 0) {
		return;
	}

	NavVec3 actualEndPos = endPos;
	if (m_pathData->pathPolys[numPolys - 1] != endRef) {
		m_navMeshQuery->closestPointOnPoly(m_pathData->pathPolys[numPolys - 1], &endPos.x, &actualEndPos.x, nullptr);
	}

	int numPathPoints = 0;
	m_navMeshQuery->findStraightPath(
		&startPos.x,
		&actualEndPos.x,
		m_pathData->pathPolys,
		numPolys,
		m_pathData->pathPoints,
		m_pathData->pathFlags,
		m_pathData->smoothPolys,
		&numPathPoints,
		MAX_POLYS
	);

	dest.reserve(numPathPoints);
	for (int i = 0; i < numPathPoints; ++i) {
		NavigationPathPoint pt;
		pt.position = NavVec3(
			m_pathData->pathPoints[i * 3],
			m_pathData->pathPoints[i * 3 + 1],
			m_pathData->pathPoints[i * 3 + 2]
		);

		const unsigned char flag = m_pathData->pathFlags[i];
		if (flag & DT_STRAIGHTPATH_START) {
			pt.flag = NavigationPathPoint::START;
		}
		else if (flag & DT_STRAIGHTPATH_END) {
			pt.flag = NavigationPathPoint::END;
		}
		else if (flag & DT_STRAIGHTPATH_OFFMESH_CONNECTION) {
			pt.flag = NavigationPathPoint::OFF_MESH;
		}
		else {
			pt.flag = NavigationPathPoint::NONE;
		}

		unsigned char areaID = 0;
		if (m_pathData->smoothPolys[i]) {
			m_navMesh->getPolyArea(m_pathData->smoothPolys[i], &areaID);
		}
		pt.areaID = areaID;

		dest.push_back(pt);
	}
}

static float NavRandomFloat() {
	static thread_local std::mt19937 rng(std::random_device{}());
	static thread_local std::uniform_real_distribution<float> dist(0.0f, 1.0f);
	return dist(rng);
}

NavVec3 NavigationMesh::getRandomPoint(const dtQueryFilter* filter, dtPolyRef* randomRef) {
	if (!m_navMeshQuery) {
		return NavVec3();
	}

	dtPolyRef polyRef = 0;
	NavVec3 randomPoint;
	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;

	m_navMeshQuery->findRandomPoint(activeFilter, NavRandomFloat, &polyRef, &randomPoint.x);

	if (randomRef) {
		*randomRef = polyRef;
	}

	return randomPoint;
}

NavVec3 NavigationMesh::getRandomPointInCircle(const NavVec3& center, float radius, const NavVec3& extents, const dtQueryFilter* filter, dtPolyRef* randomRef) {
	if (!m_navMeshQuery) {
		return center;
	}

	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;
	dtPolyRef startRef = 0;
	NavVec3 startPos;

	m_navMeshQuery->findNearestPoly(&center.x, &extents.x, activeFilter, &startRef, &startPos.x);
	if (!startRef) {
		return center;
	}

	dtPolyRef polyRef = 0;
	NavVec3 randomPoint = startPos;

	m_navMeshQuery->findRandomPointAroundCircle(startRef, &startPos.x, radius, activeFilter, NavRandomFloat, &polyRef, &randomPoint.x);

	if (randomRef) {
		*randomRef = polyRef;
	}

	return randomPoint;
}

float NavigationMesh::getDistanceToWall(const NavVec3& point, float radius, const NavVec3& extents, const dtQueryFilter* filter, NavVec3* hitPos, NavVec3* hitNormal) {
	if (!m_navMeshQuery) {
		return radius;
	}

	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;
	dtPolyRef startRef = 0;
	NavVec3 startPos;

	m_navMeshQuery->findNearestPoly(&point.x, &extents.x, activeFilter, &startRef, &startPos.x);
	if (!startRef) {
		return radius;
	}

	float hitDist = radius;
	NavVec3 pos;
	NavVec3 normal;

	m_navMeshQuery->findDistanceToWall(startRef, &startPos.x, radius, activeFilter, &hitDist, &pos.x, &normal.x);

	if (hitPos) {
		*hitPos = pos;
	}
	if (hitNormal) {
		*hitNormal = normal;
	}

	return hitDist;
}

NavVec3 NavigationMesh::raycast(const NavVec3& start, const NavVec3& end, const NavVec3& extents, const dtQueryFilter* filter, NavVec3* hitNormal) {
	if (!m_navMeshQuery) {
		return end;
	}

	const dtQueryFilter* activeFilter = filter ? filter : m_queryFilter;
	dtPolyRef startRef = 0;
	NavVec3 startPos;

	m_navMeshQuery->findNearestPoly(&start.x, &extents.x, activeFilter, &startRef, &startPos.x);
	if (!startRef) {
		return end;
	}

	float t = 0.0f;
	NavVec3 normal;
	int numPolys = 0;

	m_navMeshQuery->raycast(startRef, &startPos.x, &end.x, activeFilter, &t, &normal.x, m_pathData->pathPolys, &numPolys, MAX_POLYS);

	if (hitNormal) {
		*hitNormal = normal;
	}

	if (t >= 1.0f || t == FLT_MAX) {
		return end;
	}

	return startPos + (end - startPos) * t;
}

void NavigationMesh::setTileSize(int size) {
	m_tileSize = std::max(1, size);
}

void NavigationMesh::setCellSize(float size) {
	m_cellSize = std::max(0.01f, size);
}

void NavigationMesh::setCellHeight(float height) {
	m_cellHeight = std::max(0.01f, height);
}

void NavigationMesh::setAgentHeight(float height) {
	m_agentHeight = std::max(0.01f, height);
}

void NavigationMesh::setAgentRadius(float radius) {
	m_agentRadius = std::max(0.01f, radius);
}

void NavigationMesh::setAgentMaxClimb(float maxClimb) {
	m_agentMaxClimb = std::max(0.0f, maxClimb);
}

void NavigationMesh::setAgentMaxSlope(float maxSlope) {
	m_agentMaxSlope = std::clamp(maxSlope, 0.0f, 90.0f);
}

void NavigationMesh::setRegionMinSize(float size) {
	m_regionMinSize = std::max(0.0f, size);
}

void NavigationMesh::setRegionMergeSize(float size) {
	m_regionMergeSize = std::max(0.0f, size);
}

void NavigationMesh::setEdgeMaxLength(float length) {
	m_edgeMaxLength = std::max(0.0f, length);
}

void NavigationMesh::setEdgeMaxError(float error) {
	m_edgeMaxError = std::max(0.0f, error);
}

void NavigationMesh::setDetailSampleDistance(float distance) {
	m_detailSampleDistance = std::max(0.0f, distance);
}

void NavigationMesh::setDetailSampleMaxError(float error) {
	m_detailSampleMaxError = std::max(0.0f, error);
}

void NavigationMesh::setPadding(const NavVec3& padding) {
	m_padding = padding;
}

void NavigationMesh::setAreaCost(unsigned int areaID, float cost) {
	if (m_queryFilter && areaID < DT_MAX_AREAS) {
		m_queryFilter->setAreaCost(static_cast<int>(areaID), cost);
	}
}

float NavigationMesh::getAreaCost(unsigned int areaID) const {
	if (m_queryFilter && areaID < DT_MAX_AREAS) {
		return m_queryFilter->getAreaCost(static_cast<int>(areaID));
	}
	return 1.0f;
}

void NavigationMesh::setPartitionType(NavmeshPartitionType partitionType) {
	m_partitionType = partitionType;
}

void NavigationMesh::setDrawOffMeshConnections(bool enable) {
	m_drawOffMeshConnections = enable;
}

void NavigationMesh::setDrawNavAreas(bool enable) {
	m_drawNavAreas = enable;
}

void NavigationMesh::setDrawNavPolygons(bool enable) {
	m_drawNavPolygons = enable;
}

NavBounds NavigationMesh::getWorldBoundingBox() const {
	return m_boundingBox;
}

void NavigationMesh::OnRenderDebug() {
	if (!m_navMesh) {
		return;
	}

	const dtNavMesh* navMesh = m_navMesh;
	const std::array<float, 4> tileColor = { 0.0f, 0.75f, 1.0f, 1.0f };
	const std::array<float, 4> polyEdgeColor = { 0.0f, 0.25f, 0.5f, 1.0f };
	const std::array<float, 4> polyFillColor = { 0.0f, 0.75f, 1.0f, 0.25f };

	for (int i = 0; i < navMesh->getMaxTiles(); ++i) {
		const dtMeshTile* tile = navMesh->getTile(i);
		if (!tile || !tile->header) {
			continue;
		}

		// Tile-Bounding-Box zeichnen
		/*wgpDebugRendererAddCube(
			{ tile->header->bmin[0], tile->header->bmin[1], tile->header->bmin[2] },
			{ tile->header->bmax[0], tile->header->bmax[1], tile->header->bmax[2] },
			tileColor
		);*/

		// Polygone & Kanten zeichnen
		for (int j = 0; j < tile->header->polyCount; ++j) {
			const dtPoly* poly = &tile->polys[j];
			if (poly->getType() == DT_POLYTYPE_OFFMESH_CONNECTION) {
				continue;
			}

			const dtPolyDetail* pd = &tile->detailMeshes[j];
			for (int k = 0; k < pd->triCount; ++k) {
				const unsigned char* t = &tile->detailTris[(pd->triBase + k) * 4];
				std::array<float, 3> triVerts[3];

				for (int m = 0; m < 3; ++m) {
					if (t[m] < poly->vertCount) {
						const float* v = &tile->verts[poly->verts[t[m]] * 3];
						triVerts[m] = { v[0], v[1], v[2] };
					}
					else {
						const float* v = &tile->detailVerts[(pd->vertBase + t[m] - poly->vertCount) * 3];
						triVerts[m] = { v[0], v[1], v[2] };
					}
				}

				// Halbtransparentes Dreieck füllen
				wgpDebugRendererAddTriangle(triVerts[0], triVerts[1], triVerts[2], polyFillColor);

				// Äußere Polygon-Kanten nachziehen
				for (int m = 0, n = 2; m < 3; n = m++) {
					if (((t[3] >> (n * 2)) & 0x3) != 0) {
						wgpDebugRendererAddLine(triVerts[n], triVerts[m], polyEdgeColor);
					}
				}
			}
		}
	}

	if (m_drawOffMeshConnections) {
		for (auto& conn : m_offMeshConnections) {
			conn.OnRenderDebug();
		}
	}

	if (m_drawNavAreas) {
		for (auto& area : m_navAreas) {
			area.OnRenderDebug();
		}
	}

	if (m_drawNavPolygons) {
		for (auto& poly : m_navPolygons) {
			poly.OnRenderDebug();
		}
	}
}