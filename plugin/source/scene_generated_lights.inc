// SPDX-License-Identifier: GPL-3.0-or-later
// Public Maxon SDK evaluated caches / InstanceObject / MoData only. Included
// inside IncrementalScene; no evaluation, scene mutation or renderer API here.
void GeneratorLightDiagnostic(Root& root, const String& message)
{
	if (root.lightDiagnostic == message) return;
	root.lightDiagnostic = message;
	if (message.IsPopulated()) MaterialDiagnostic(String("Cyclex [X]: ") + message + String("\n"));
}
Bool HasSourceLight(BaseObject *first, Int depth = 0)
{
	if (depth >= 64) return false;
	for (BaseObject *o = first; o; o = o->GetNext())
		if (IsSceneLight(o) || HasSourceLight(o->GetDown(), depth + 1)) return true;
	return false;
}
Bool LightOnlySourceTree(BaseObject *first, Int depth = 0)
{
	if (depth >= 64) return false;
	for (BaseObject *o = first; o; o = o->GetNext())
	{
		if (!IsSceneLight(o) && !o->IsInstanceOf(Onull) && !o->IsInstanceOf(Omgcloner)) return false;
		if (!LightOnlySourceTree(o->GetDown(), depth + 1)) return false;
	}
	return true;
}
Bool ConsumedLightSource(BaseObject *object)
{
	for (BaseObject *parent = object->GetUp(); parent; parent = parent->GetUp())
	{
		if (!parent->GetDeformMode()) continue;
		if (parent->IsInstanceOf(Omgcloner)) return true;
		if (Int *index = rootLookup.FindValue(parent))
			if (roots[*index].active && roots[*index].generatedPresent) return true;
	}
	return false;
}
maxon::Result<void> GeneratedLightNode(Root& root, BaseObject *source,
	const Matrix& world, const String& path, const Inherited& inheritance)
{
	iferr_scope;
	Int index = -1;
	if (motionOnly)
	{
		const Int *known = root.lightLookup.FindValue(path);
		if (!known || !root.generatedLights[*known].active || !root.generatedLights[*known].initialized)
			return maxon::OK; // Creation/retirement waits for non-draw capture.
	}
	if (Int *old = root.lightLookup.FindValue(path))
	{
		index = *old;
		auto& item = root.generatedLights[index];
		if (!item.active)
		{
			item.id = nextId++; // A retired slot gets a fresh entity, not a growing history.
			item.active = true;
			item.initialized = false;
			item.lightState = LightState();
		}
	}
	if (index < 0)
	{
		if (root.generatedLights.GetCount() >= 4096)
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Generator light registry exceeds 4096 entries; Reload to compact it."_s);
		index = root.generatedLights.GetCount();
		auto& item = root.generatedLights.Append() iferr_return;
		item.path = path;
		item.id = nextId++;
		if (Int *old = root.lightLookup.FindValue(path)) *old = index;
		else root.lightLookup.Insert(path, index) iferr_return;
	}
	if (!root.lightRegistryRegistered)
	{
		generatedLightRoots.Append(root.index) iferr_return;
		root.lightRegistryRegistered = true;
	}
	auto& item = root.generatedLights[index];
	item.seen = true;
    DiagnosticEntity(item.id,source,item.path);
	LightFields(source, item.id, item.lightState, inheritance, &world, &item.on, item.record, item.initialized) iferr_return;
	item.initialized = item.lightState.haveLight;
	return maxon::OK;
}
maxon::Result<void> RetireGeneratedLights(Root& root, Bool all = false)
{
	iferr_scope;
	for (auto& item : root.generatedLights)
		if (item.active && (all || !item.seen))
		{
			Word(delta::Light, item.id, 0, 0) iferr_return;
			ResolveLightWarning(item.lightState);RetireLightResources(item.lightState);
			item.active = item.on = false;
		}
	root.generatedPresent = root.generatedOn = false;
	for (const auto& item : root.generatedLights)
	{
		root.generatedPresent = root.generatedPresent || item.active;
		root.generatedOn = root.generatedOn || (item.active && item.on);
	}
	return maxon::OK;
}
// One root and its descendants. world is the effective matrix of that root,
// so a referenced prototype's root matrix is never applied a second time.
maxon::Result<void> LightReference(Root& root, BaseObject *object, const Matrix& world,
	const String& path, const Inherited& inheritance, Int depth = 0, Bool referenced = true)
{
	iferr_scope;
	if (!object) return maxon::OK;
	if (depth >= 64)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Light instance/cache recursion exceeds 64 levels."_s);
	Inherited state = inheritance;
	if (object->GetRenderMode() != MODE_UNDEF) state.visible = object->GetRenderMode() == MODE_ON;
	const LayerData *layer = object->GetLayerData(document);
	state.layerExcluded = state.layerExcluded || (layer && !layer->render);
	state.objectProperties = ResolveObjectSettings(object, inheritance.objectProperties);
	state.excluded = state.layerExcluded || state.objectProperties.excluded;
	if (IsSceneLight(object))
	{
		if (referenced || !object->GetBit(BIT_CONTROLOBJECT))
			GeneratedLightNode(root, object, world, path, state) iferr_return;
		return maxon::OK;
	}
	if (object->IsInstanceOf(Oinstance))
	{
		auto *instance = static_cast<InstanceObject *>(object);
		auto *source = const_cast<BaseObject *>(instance->GetReferenceObject(document));
		if (!source || source == object) return maxon::OK;
		if (instance->IsMultiInstance())
		{
			// GetInstanceMatrix is already global (SDK contract). This delta is
			// identity for an unmodified native instance, and only adapts a
			// reference reached through another virtual instance's transform.
			const Matrix delta = world * ~object->GetMg();
			for (UInt i = 0; i < instance->GetInstanceCount(); ++i)
				LightReference(root, source, delta * instance->GetInstanceMatrix(i),
					path + String("/instance/") + String::IntToString(Int64(i)), state, depth + 1) iferr_return;
		}
		else LightReference(root, source, world, path + String("/reference"), state, depth + 1) iferr_return;
		return maxon::OK;
	}
	if (object->IsInstanceOf(Omgcloner) && object->GetDeformMode())
	{
		Bool handled = false;
		ClonerLights(root, object, world, path + String("/cloner"), state, handled, depth + 1) iferr_return;
		if (handled) return maxon::OK;
	}
	BaseObject *cache = object->GetDeformCache();
	if (!cache) cache = object->GetCache();
	if (cache)
	{
		Int n = 0;
		for (auto *c = cache; c; c = c->GetNext(), ++n)
			LightReference(root, c, world * c->GetMl(), path + String("/cache/") + String::IntToString(n),
				state, depth + 1, false) iferr_return;
		return maxon::OK; // Cache is authoritative; do not also emit its source.
	}
	Int n = 0;
	for (auto *child = object->GetDown(); child; child = child->GetNext(), ++n)
		LightReference(root, child, world * child->GetMl(), path + String("/child/") + String::IntToString(n),
			state, depth + 1, referenced) iferr_return;
	return maxon::OK;
}
maxon::Result<void> ClonerLights(Root& root, BaseObject *cloner, const Matrix& world,
	const String& path, const Inherited& inheritance, Bool& handled, Int depth = 0)
{
	iferr_scope;
	handled = false;
	if (!HasSourceLight(cloner->GetDown())) return maxon::OK;
	BaseTag *tag = cloner->GetTag(ID_MOTAGDATA);
	if (!tag) return maxon::OK; // Evaluated cache remains the fallback.
	GetMoDataMessage query;
	if (!tag->Message(MSG_GET_MODATA, &query) || !query.modata) return maxon::OK;
	MoData *data = query.modata;
	const Int count = data->GetCount();
	auto matrices = data->GetMatrixArray(MODATA_MATRIX);
	auto flags = data->GetLongArray(MODATA_FLAGS, MOGENFLAG_CLONE_ON);
	if (count && !matrices) return maxon::OK;
	maxon::BaseArray<BaseObject *> sources;
	for (BaseObject *source = cloner->GetDown(); source; source = source->GetNext()) sources.Append(source) iferr_return;
	// Public SDK documents _instIndex as instance metadata, not as the
	// index of a direct child of this Cloner. Do not assume these are equal.
	// Multiple source hierarchies use evaluated InstanceObject references.
	// MoData fallback is unambiguous for one source (which may contain many lights).
	if (sources.GetCount() != 1) return maxon::OK;
	handled = true;
	for (Int i = 0; i < count; ++i)
	{
		if (flags && (!(flags[i] & MOGENFLAG_CLONE_ON) || (flags[i] & MOGENFLAG_DISABLE))) continue;
		Int sourceIndex = 0;
		// MoData matrices are evaluated in Cloner space, including effectors.
		// No ExecutePasses, temporary editable copy, or source-root transform bake.
		LightReference(root, sources[sourceIndex], world * matrices[i], path + String("/") +
			String::IntToString(Int64(i)) + String("/source/") + String::IntToString(sourceIndex), inheritance, depth + 1) iferr_return;
	}
	return maxon::OK;
}
void BeginGeneratedLights(Root& root)
{
	root.moDataLights = false;
	for (auto& item : root.generatedLights) item.seen = false;
}
maxon::Result<void> FinishGeneratedLights(Root& root, BaseObject *owner)
{
	iferr_scope;
	RetireGeneratedLights(root) iferr_return;
	const Bool generator = owner->IsInstanceOf(Omgcloner) || owner->IsInstanceOf(Osymmetry) || owner->IsInstanceOf(Osymmetrygenerator);
	const Bool sourceLights = generator && HasSourceLight(owner->GetDown());
	if (sourceLights && !root.generatedPresent && !root.moDataLights && owner->GetDeformMode())
	{
		if (owner->IsInstanceOf(Osymmetry) || owner->IsInstanceOf(Osymmetrygenerator))
			GeneratorLightDiagnostic(root, String("Symmetry '") + owner->GetName() + String("' type=") +
				String::IntToString(owner->GetType()) + String(" has no evaluated light instances. A reflection adapter is required; source lights are retained."));
		else if (owner->IsInstanceOf(Omgcloner))
			GeneratorLightDiagnostic(root, String("Cloner '") + owner->GetName() +
				String("': evaluated light references/MoData source mapping are unavailable (or no clones are enabled). No source index was guessed."));
	}
	else GeneratorLightDiagnostic(root, String());
	return maxon::OK;
}
