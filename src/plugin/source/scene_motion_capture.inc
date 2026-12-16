// Refresh inherited assignment axes from owned metadata and native matrices;
// never traverse Selection/UVW/tag data merely because an object was moved.
maxon::Result<void> MotionBindings(Surface& surface, PolygonObject *mesh, const Matrix& world)
{
	iferr_scope;
	if (!surface.metadataInitialized) return maxon::OK;
	auto& meta = surface.bindingMetadata;
	for (Int slot = 0; slot < surface.usedAssignments.GetCount(); ++slot)
	{
		const auto& binding = surface.assignments[surface.usedAssignments[slot]];
        // SDK projection refresh belongs to the safe data poll, never Draw.
        if (binding.projectionActive) continue;
		// Only an axis outside the mesh that does not travel with it has to follow the motion.
		if (binding.axisMode != AXIS_WORLD && binding.axisMode != AXIS_NATIVE) continue;
		Matrix relative;
		if (binding.axisMode == AXIS_WORLD)
		{
			auto *owner = static_cast<BaseObject *>(binding.owner->GetLink(document));
			if (!owner) continue;
			relative = owner->GetMg();
		}
		else if (binding.native)
		{
			auto *owner = static_cast<BaseObject *>(binding.owner->GetLink(document));
			if (!owner) continue; // Safe data poll will reconcile a removed owner.
			if (owner != mesh && world != owner->GetMg()) relative = ~world * owner->GetMg();
		}
		RawMatrix(meta.GetFirst() + delta::binding::kMetaHeader + slot * delta::binding::kRecord + 72, relative);
	}
	const UInt64 hash = delta::Hash(meta.GetFirst(), unsigned(meta.GetCount()));
	if (hash != surface.metadataHash)
	{
		Add({ surface.id, delta::Mesh, delta::binding::kMetaField }, meta.GetFirst(), meta.GetCount()) iferr_return;
		surface.metadataHash = hash;
	}
	return maxon::OK;
}
// A Draw observer only reads evaluated transforms and light values. It never
// discovers entities, translates graphs, reads mesh/tag buffers or stops tasks.
maxon::Result<void> MotionRoot(Root& root, UInt64 now, Bool force = false, UInt64 interval = 80)
{
	iferr_scope;
	if (!root.active || !root.initialized || (!force && now - root.lastMotionCheck < interval))
		return maxon::OK;
	auto *object = static_cast<BaseObject *>(root.link->GetLink(document));
	if (!object) return maxon::OK;
	root.lastMotionCheck = now;
	const Bool wasMotion = motionOnly;
	motionOnly = true;
	const UInt64 started = cinecycles::platform::NowMicroseconds();
	finally
	{
		motionOnly = wasMotion;
		root.motionCostUs = cinecycles::platform::NowMicroseconds() - started;
	};
	const Inherited inheritance = Inheritance(object);
    if(root.curveOn) {
        CurveObjectFields(root,object,inheritance) iferr_return;
        return maxon::OK; // No spline/point buffers or SDK interpolation from Draw.
    }
    if (object->GetType() == Ofpgroup)
    {
        if (root.particleOn) { ParticleObjectFields(root,object,inheritance) iferr_return; }
        return maxon::OK;
    }
	if (IsSceneLight(object))
	{
		if (ConsumedLightSource(object))
		{
			Word(delta::Light, root.id, 0, 0) iferr_return;
			root.lightOn = false;
		}
		else
		{ LightFields(object, root.id, root.lightState, inheritance, nullptr, &root.lightOn) iferr_return; }
		return maxon::OK;
	}
	// A large Cloner/Instance is walked again only when something it depends on moved or was rebuilt: the
	// evaluated cache, the owner chain or the time. The data audit still re-reads it without this shortcut.
	const Bool large = root.surfaces.GetCount() + root.placed > 256;
	const UInt64 largeStamp = large ? LargeRootStamp(object) : 0;
	if (large && largeStamp == root.largeStamp)
		return maxon::OK;
	// Reuse evaluated SDK caches/MoData and the existing light translator; new
	// paths/retirements and hierarchy reconciliation wait for a safe data poll.
	if (root.moDataLights && object->IsInstanceOf(Omgcloner) && object->GetDeformMode())
	{
		Bool complete = false;
		ClonerLights(root, object, object->GetMg(), "modata"_s, inheritance, complete) iferr_return;
	}
	BaseObject *cache = object->GetDeformCache();
	const Bool deform = cache != nullptr;
	if (!cache) cache = object->GetCache();
	UInt64 signature = 14695981039346656037ull;
	if (cache)
	{
		CacheTree(root, cache, object->GetMg(), String(deform ? "d" : "c"), inheritance, signature, false) iferr_return;
	}
	else if (object->IsInstanceOf(Opolygon) && !object->GetBit(BIT_CONTROLOBJECT))
	{
		SurfaceNode(root, static_cast<PolygonObject *>(object), object->GetMg(), "source"_s, inheritance, false) iferr_return;
	}
	root.largeStamp = large ? largeStamp : 0;
	root.generatedPresent = root.generatedOn = false;
	for (const auto& light : root.generatedLights)
	{
		root.generatedPresent = root.generatedPresent || light.active;
		root.generatedOn = root.generatedOn || (light.active && light.on);
	}
	return maxon::OK;
}
Bool PollMotion()
{
	iferr_scope_handler
	{
		CaptureFailure("interactive transforms/lights"_s, String(err.ToString()));
		return false;
	};
	if (!GeIsMainThread() || !document || !initialized) return false;
	if (!Flush()) return false;
	if (!referenceOnly && !updates.IsEmpty()) return true;
	CameraFields() iferr_return;
	const UInt64 now = GetTickCount64();
	++stats.motionPolls;
	AutoAlloc<AtomArray> selected;
	if (!selected) return false;
	document->GetActiveObjects(*selected, GETACTIVEOBJECTFLAGS::NONE);
	// Edited objects follow the pointer. A root that is expensive to read (large generator cache) is
	// read less often: about 1/8 of the time, but at least every 80 ms.
	const auto direct = [&](BaseObject *object) -> maxon::Result<void>
	{
		iferr_scope;
		if (Int *index = rootLookup.FindValue(object))
		{
			Root& root = roots[*index];
			MotionRoot(root, now, false, ClampValue(UInt64(root.motionCostUs * 8 / 1000), UInt64(10), UInt64(80))) iferr_return;
		}
		return maxon::OK;
	};
	const UInt64 directStart = cinecycles::platform::NowMicroseconds();
	for (Int32 i = 0; i < selected->GetCount(); ++i)
	{
		BaseObject *first = static_cast<BaseObject *>(selected->GetIndex(i));
		for (BaseObject *object = first; object; object = object->GetUp())
			{ direct(object) iferr_return; }
		// Children move with a selected parent. Whatever exceeds the budget is left to the sweep below.
		BaseObject *object = first->GetDown();
		while (object && cinecycles::platform::NowMicroseconds() - directStart < 3000)
		{
			direct(object) iferr_return;
			if (object->GetDown())
			{
				object = object->GetDown();
				continue;
			}
			while (object != first && !object->GetNext())
				object = object->GetUp();
			object = object == first ? nullptr : object->GetNext();
		}
	}
	// Animated/simulated and recently edited roots share one time budget and obey the live-update policy; selected
	// objects above do not. At least one due root is read, the next poll continues after it, so no root starves.
	{
		const UInt64 budgetStart = cinecycles::platform::NowMicroseconds();
		const auto spent = [&]() { return cinecycles::platform::NowMicroseconds() - budgetStart >= 4000; };
		const Int count = dynamicRoots.GetCount();
		for (Int step = 0; step < count; ++step)
		{
			const Int slot = (motionDynamicCursor + step) % count;
			Root& root = roots[dynamicRoots[slot]];
			if (Deferred(root)) continue;
			MotionRoot(root, now) iferr_return;
			if (spent())
			{
				motionDynamicCursor = (slot + 1) % count;
				break;
			}
		}
		for (Int index : recentRoots)
		{
			if (spent()) break;
			if (!Deferred(roots[index])) { MotionRoot(roots[index], now) iferr_return; }
		}
	}
	// Every root keeps its 80 ms period, so one sweep per 80 ms is enough.
	const UInt64 start = cinecycles::platform::NowMicroseconds();
	const Bool sweep = now - lastMotionSweep >= 80;
	if (sweep)
		lastMotionSweep = now;
	for (Int visited = 0; sweep && visited < roots.GetCount() && cinecycles::platform::NowMicroseconds() - start < 2000; ++visited)
	{
		if (motionCursor >= roots.GetCount()) motionCursor = 0;
		Root& root = roots[motionCursor++];
		if (!Deferred(root)) { MotionRoot(root, now) iferr_return; }
	}
	CameraFields() iferr_return; // Generated-light enable state affects automatic light.
	return Flush();
}
UInt64 LargeRootStamp(BaseObject *object) const
{
	const auto mix = [](UInt64 value, UInt64 item) { return (value ^ item) * 1099511628211ull; };
	UInt64 value = DataStamp(object);
	const Matrix world = object->GetMg();
	value = delta::Hash(reinterpret_cast<const unsigned char *>(&world), sizeof(world), value);
	value = mix(value, UInt64(document->GetTime().GetHashCode()));
	for (const BaseObject *cache : { object->GetDeformCache(), object->GetCache() })
	{
		value = mix(value, reinterpret_cast<UInt64>(cache));
		if (cache)
			value = mix(value, UInt64(cache->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE | DIRTYFLAGS::MATRIX)));
	}
	if (object->IsInstanceOf(Oinstance))
		if (const BaseObject *reference = static_cast<InstanceObject *>(object)->GetReferenceObject(document))
			value = mix(value, UInt64(reference->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE | DIRTYFLAGS::MATRIX)));
	return value ? value : 1;
}
// Coarse data checks deliberately avoid cache/tag names and raw array access.
// Parent data catches inherited settings; world matrices are polled separately.
static UInt64 DataStamp(BaseObject *object)
{
	UInt64 value = 14695981039346656037ull;
	for (BaseObject *owner = object; owner; owner = owner->GetUp())
	{
		value = (value ^ UInt64(owner->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE))) * 1099511628211ull;
		value = (value ^ UInt64(owner->GetHDirty(HDIRTYFLAGS::TAG | HDIRTYFLAGS::OBJECT_HIERARCHY |
			HDIRTYFLAGS::NBITS | HDIRTYFLAGS::ANIMATION))) * 1099511628211ull;
	}
	// G1: an Instance root also changes when its reference (another root) is edited.
	if (object && object->IsInstanceOf(Oinstance))
		if (const BaseObject *reference = static_cast<InstanceObject *>(object)->GetReferenceObject(object->GetDocument()))
		{
			value = (value ^ UInt64(reference->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE | DIRTYFLAGS::MATRIX))) * 1099511628211ull;
			value = (value ^ UInt64(reference->GetHDirty(HDIRTYFLAGS::TAG | HDIRTYFLAGS::OBJECT_HIERARCHY))) * 1099511628211ull;
		}
	return value;
}
maxon::Result<void> SceneReadBarrier()
{
	if (!::cinecycles::CaptureContext() || motionOnly)
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Mesh/UVW capture requires a non-draw main-thread context."_s);
	// During a move evaluation the views draw after it: there is no draw thread to stop.
	if (!viewsStopped && !::cinecycles::MoveEvaluationFlag())
	{
		// Public SDK barrier, once per data poll and only when native cache data
		// must actually be inspected. Never called for camera/matrix-only Draw.
		StopDrawViewsThread();
		viewsStopped = true;
		++stats.readBarriers;
	}
	return maxon::OK;
}
