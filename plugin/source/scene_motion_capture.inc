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
		Matrix relative;
		if (binding.native)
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
maxon::Result<void> MotionRoot(Root& root, UInt64 now, Bool force = false)
{
	iferr_scope;
	if (!root.active || !root.initialized || (!force && now - root.lastMotionCheck < 80))
		return maxon::OK;
	auto *object = static_cast<BaseObject *>(root.link->GetLink(document));
	if (!object) return maxon::OK;
	root.lastMotionCheck = now;
	const Bool wasMotion = motionOnly;
	motionOnly = true;
	finally { motionOnly = wasMotion; };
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
	for (Int32 i = 0; i < selected->GetCount(); ++i)
		for (auto *object = static_cast<BaseObject *>(selected->GetIndex(i)); object; object = object->GetUp())
			if (Int *index = rootLookup.FindValue(object)) MotionRoot(roots[*index], now) iferr_return;
	for (Int index : dynamicRoots) MotionRoot(roots[index], now) iferr_return;
	for (Int index : recentRoots) MotionRoot(roots[index], now) iferr_return;
	const UInt64 start = GetTickCount64();
	for (Int visited = 0; visited < roots.GetCount() && GetTickCount64() - start < 2; ++visited)
	{
		if (motionCursor >= roots.GetCount()) motionCursor = 0;
		MotionRoot(roots[motionCursor++], now) iferr_return;
	}
	CameraFields() iferr_return; // Generated-light enable state affects automatic light.
	return Flush();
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
	if (!GeIsMainThreadAndNoDrawThread() || motionOnly)
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Mesh/UVW capture requires a non-draw main-thread context."_s);
	if (!viewsStopped)
	{
		// Public SDK barrier, once per data poll and only when native cache data
		// must actually be inspected. Never called for camera/matrix-only Draw.
		StopDrawViewsThread();
		viewsStopped = true;
		++stats.readBarriers;
	}
	return maxon::OK;
}
