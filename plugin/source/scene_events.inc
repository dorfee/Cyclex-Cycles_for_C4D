// SPDX-License-Identifier: GPL-3.0-or-later
// SP1: Event-driven scene updates infrastructure

#pragma once

// UpdateCategory: semantic categories of scene changes
enum class UpdateCategory : Int32 {
	TRANSFORM = 0,
	CAMERA = 1,
	LIGHT = 2,
	GEOMETRY = 3,
	MATERIAL = 4,
	INSTANCE = 5,
	SHADER = 6,
	RENDER_SETTINGS = 7,
	VOLUME = 8,
	ANIMATION = 9,
	EXPRESSION = 10,
	COUNT = 11
};

// UpdatePolicy: control when categories are sent
enum class UpdatePolicy : Int32 {
	OFF = 0,
	AFTER_EDIT = 1,
	ON = 2
};

// LiveUpdatePolicies: per-category configuration
struct LiveUpdatePolicies {
	UpdatePolicy transforms = UpdatePolicy::ON;
	UpdatePolicy camera = UpdatePolicy::ON;
	UpdatePolicy lights = UpdatePolicy::ON;
	UpdatePolicy geometry = UpdatePolicy::AFTER_EDIT;
	UpdatePolicy materials = UpdatePolicy::ON;
	UpdatePolicy instances = UpdatePolicy::ON;
	UpdatePolicy shaders = UpdatePolicy::ON;
	UpdatePolicy render_settings = UpdatePolicy::AFTER_EDIT;
	UpdatePolicy volume = UpdatePolicy::ON;
	UpdatePolicy animation = UpdatePolicy::ON;
	UpdatePolicy expression = UpdatePolicy::ON;
};

// IncrementalSceneEventDriven: state for event-driven updates
struct IncrementalSceneEventDriven {
	UInt32 lastFlags = 0;
	Bool isDragging = false;

	maxon::Result<void> OnExecutionEvent(UInt32 flags) {
		lastFlags = flags;
		isDragging = (flags != 0);
		return maxon::OK;
	}

	maxon::Result<void> ProcessEventUpdateIfNeeded(void *scenePtr, void *docPtr, Int32 categoryMask) {
		return maxon::OK;
	}
};
