#include "Navigable.h"

Navigable::Navigable() : m_enabled(true) {
}

Navigable::Navigable(const NavMeshSource& source) : m_enabled(true) {
	m_sources.push_back(source);
}

Navigable::~Navigable() {
}

void Navigable::addSource(const NavMeshSource& source) {
	m_sources.push_back(source);
}

void Navigable::clearSources() {
	m_sources.clear();
}

const std::vector<NavMeshSource>& Navigable::getSources() const {
	return m_sources;
}

std::vector<NavMeshSource>& Navigable::getSources() {
	return m_sources;
}

NavBounds Navigable::getWorldBoundingBox() const {
	NavBounds totalBounds;
	for (const auto& src : m_sources) {
		if (src.worldBounds.isDefined()) {
			totalBounds.merge(src.worldBounds);
		}
	}
	return totalBounds;
}

bool Navigable::isEnabled() const {
	return m_enabled;
}

void Navigable::setEnabled(bool enabled) {
	m_enabled = enabled;
}