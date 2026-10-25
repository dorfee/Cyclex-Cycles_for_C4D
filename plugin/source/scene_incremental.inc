// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside namespace cinecycles in scene_export.cpp, deliberately reusing
// the existing LuxC4D/SDK Exporter rather than introducing another translator.

struct IncrementalScene
{
	struct Update
	{
		delta::Key key;
		Bytes data;
	};
	struct Surface
	{
		String path;
		UInt64 id = 0;
		BaseObject *identity = nullptr; // Compared only after fresh cache traversal.
		UInt32 dirty = 0;
		UInt64 tags = 0;
		Int32 type = 0, points = 0, faces = 0;
		Matrix matrix;
		Bool initialized = false;
		Bool renderable = false;
		maxon::BaseArray<UInt64> bindings;
		maxon::BaseArray<TriangleSource> triangleSources;
		UInt64 topology = 0, uvStamp = 0;
		Bool uvInitialized = false;
	};
	struct Root
	{
		BaseLink *link = nullptr;
		UInt64 id = 0;
		Int index = 0;
		Bool recentQueued = false, lightOn = false;
		maxon::BaseArray<Surface> surfaces;
		UInt64 signature = 0, tags = 0, lastCheck = 0, lastChange = 0, missingCacheSince = 0;
		UInt32 dirty = 0, cacheDirty = 0;
		Bool initialized = false, seen = false, active = true, dynamic = false, light = false;
	};
	struct MaterialSource
	{
		BaseLink *link = nullptr;
		UInt64 id = 0, lastCheck = 0;
		UInt32 dirty = 0;
		Bool initialized = false, active = true;
	};
	BaseDocument *document = nullptr;
	delta::Mailbox *mailbox = nullptr;
	OcioConverter *ocio = nullptr; // Main-thread converter owned by Preview.
	maxon::BaseArray<Root> roots;
	maxon::BaseArray<Int> dynamicRoots, recentRoots, lightRoots;
	UInt32 lastDocumentStamp = 0;
	BaseTime lastTime;
	UInt64 lastWalk = 0;
	maxon::BaseArray<MaterialSource> materials;
	maxon::HashMap<BaseList2D *, Int> rootLookup, materialLookup;
	maxon::BaseArray<Update> updates;
	UInt64 nextId = 2, lastStructure = 0, cycleStarted = 0;
	UInt32 hierarchyDirty = 0;
	Int cursor = 0, materialCursor = 0;
	Bool initialized = false, finalCamera = false, referenceOnly = false;
	Int32 width = 0, height = 0;
	UChar camera[56]{};
	UInt64 cameraIdentity = 0;
	String cameraLabel;
	IncrementalStats stats;
	String error;
	UInt32 flushFailures = 0;

	~IncrementalScene()
	{
		for (auto& root : roots)
			BaseLink::Free(root.link);
		for (auto& material : materials)
			BaseLink::Free(material.link);
	}
	maxon::Result<void> Add(delta::Key key, const UChar *data, Int size)
	{
		iferr_scope;
		Update& update = updates.Append() iferr_return;
		update.key = key;
		update.data.Resize(size) iferr_return;
		CopyMem(data, update.data.GetFirst(), size);
		return maxon::OK;
	}
	maxon::Result<void> Word(UInt32 kind, UInt64 id, UInt32 field, UInt32 value)
	{
		UChar bytes[4];
		Put32(bytes, value);
		return Add({ id, kind, field }, bytes, 4);
	}
	maxon::Result<void> MatrixField(UInt64 id, const Matrix& matrix)
	{
		UChar bytes[48];
		PutMatrix(bytes, matrix);
		return Add({ id, delta::Object, 1 }, bytes, 48);
	}
	maxon::Result<void> MaterialFields(BaseMaterial *source, UInt64 id)
	{
		iferr_scope;
		Exporter controls;
		controls.document = document;
		controls.ocio = ocio;
		controls.renderInit.Init(document);
		controls.stableSlots = true;
		const UInt32 slot = controls.MaterialSlot(source) iferr_return;
		if (controls.error.IsPopulated())
		{
			error = controls.error;
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		UChar bytes[52];
		WriteMaterial(bytes, controls.materials[slot]);
		Word(delta::Material, id, 0, 1) iferr_return;
		Add({ id, delta::Material, 1 }, bytes, 4) iferr_return;
		Add({ id, delta::Material, 2 }, bytes + 4, 12) iferr_return;
		Add({ id, delta::Material, 3 }, bytes + 16, 12) iferr_return;
		for (UInt32 f = 4; f <= 9; ++f)
			Add({ id, delta::Material, f }, bytes + 28 + (f - 4) * 4, 4) iferr_return;
		return maxon::OK;
	}
	maxon::Result<UInt64> MaterialId(BaseMaterial *source)
	{
		iferr_scope;
		if (!source)
			return UInt64(1);
		if (Int *index = materialLookup.FindValue(source))
		{
			auto& item = materials[*index];
			if (item.link->GetLink(document) == source)
				return item.id;
		}
		MaterialSource item;
		item.link = BaseLink::Alloc();
		if (!item.link)
			return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
		item.link->SetLink(source);
		item.id = nextId++;
		const Int index = materials.GetCount();
		materials.Append(item) iferr_return;
		materialLookup.Insert(source, index) iferr_return;
		MaterialFields(source, item.id) iferr_return;
		materials[index].initialized = true;
		materials[index].dirty = source->GetDirty(DIRTYFLAGS::DATA);
		materials[index].lastCheck = GetTickCount64();
		return item.id;
	}
	Bool Flush()
	{
		iferr_scope_handler
		{
			return false;
		};
		if (referenceOnly || updates.IsEmpty())
			return true;
		maxon::BaseArray<delta::Field> fields;
		fields.Resize(updates.GetCount()) iferr_return;
		for (Int i = 0; i < updates.GetCount(); ++i)
			fields[i] = { updates[i].key, updates[i].data.GetFirst(), unsigned(updates[i].data.GetCount()) };
		if (!mailbox->Publish(fields.GetFirst(), unsigned(fields.GetCount()), GetTickCount64()))
		{
			if (++flushFailures >= 20)
			{
				error = "Could not publish captured state; Reload Scene is required."_s;
				return false;
			}
			return true; // Keep captured work; retry without losing dirty state.
		}
		flushFailures = 0;
		updates.Reset();
		return true;
	}
	static UInt64 Tags(BaseObject *object)
	{
		UInt64 h = 14695981039346656037ull;
		for (BaseObject *parent = object; parent; parent = AssignmentParent(parent))
			for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
			{
				if (tag->IsInstanceOf(Tuvw))
					continue; // UV dirty state has its own absolute field, not geometry/shading.
				h = (h ^ UInt64(tag->GetType())) * 1099511628211ull;
				h = (h ^ reinterpret_cast<UInt64>(tag)) * 1099511628211ull;
				h = (h ^ UInt64(tag->GetName().GetHashCode())) * 1099511628211ull;
				h = (h ^ UInt64(tag->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::SELECT))) * 1099511628211ull;
				if (tag->IsInstanceOf(Tpolygonselection))
				{
					const BaseSelect *selection = static_cast<SelectionTag *>(tag)->GetBaseSelect();
					if (selection)
						h = (h ^ UInt64(selection->GetDirty())) * 1099511628211ull;
				}
			}
		return h;
	}
	static UInt64 UvStamp(PolygonObject *mesh)
	{
		UInt64 stamp = 14695981039346656037ull;
		for (BaseTag *tag = mesh->GetFirstTag(); tag; tag = tag->GetNext())
			if (tag->IsInstanceOf(Tuvw))
			{
				stamp = (stamp ^ reinterpret_cast<UInt64>(tag)) * 1099511628211ull;
				stamp = (stamp ^ UInt64(tag->GetName().GetHashCode())) * 1099511628211ull;
				stamp = (stamp ^ UInt64(tag->GetDirty(DIRTYFLAGS::DATA))) * 1099511628211ull;
				stamp = (stamp ^ UInt64(static_cast<UVWTag *>(tag)->GetDataCount())) * 1099511628211ull;
			}
		return stamp;
	}
	maxon::Result<void> UvFields(Surface& surface, PolygonObject *mesh)
	{
		iferr_scope;
		const UInt64 stamp = UvStamp(mesh);
		if (surface.uvInitialized && surface.uvStamp == stamp)
			return maxon::OK;
		Bytes bytes;
		bytes.Resize(delta::kUvHeader) iferr_return;
		ClearMem(bytes.GetFirst(), bytes.GetCount());
		Put32(bytes.GetFirst(), delta::kUvVersion);
		Put32(bytes.GetFirst() + 4, UInt32(surface.triangleSources.GetCount()));
		delta::W64(bytes.GetFirst() + 8, surface.topology);
		UInt32 ordinal = 0, maps = 0;
		for (BaseTag *tag = mesh->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (!tag->IsInstanceOf(Tuvw))
				continue;
			const UInt32 current = ordinal++;
			if (current >= delta::kMaxUvMaps)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "More than 64 UVW tags on one mesh."_s);
			auto *uvTag = static_cast<UVWTag *>(tag);
			const auto handle = uvTag->GetDataAddressR();
			if (!handle || uvTag->GetDataCount() != mesh->GetPolygonCount())
			{
				GePrint(String("Cinecycles: UVW polygon domain unavailable on '") + mesh->GetName() + String("'."));
				continue; // No guessed source/cache UVs and no fabricated zero coordinates.
			}
			const String name = tag->GetName();
			const Int32 nameBytes = name.GetCStringLen(STRINGENCODING::UTF8);
			if (nameBytes < 0 || UInt32(nameBytes) > delta::kMaxUvName)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "UVW name exceeds UTF-8 limit."_s);
			maxon::BaseArray<Char> encoded;
			encoded.Resize(Int(nameBytes) + 1) iferr_return;
			name.GetCString(encoded.GetFirst(), encoded.GetCount(), STRINGENCODING::UTF8);
			const UInt64 coordinateBytes = UInt64(surface.triangleSources.GetCount()) * 24;
			const UInt64 size = UInt64(bytes.GetCount()) + 8 + UInt64(nameBytes) + coordinateBytes;
			if (size > scene_limits::kMaxSnapshotBytes)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "UVW data exceeds 256 MiB budget."_s);
			const Int start = bytes.GetCount();
			bytes.Resize(Int(size)) iferr_return;
			UChar *record = bytes.GetFirst() + start;
			Put32(record, current);
			Put32(record + 4, UInt32(nameBytes));
			CopyMem(encoded.GetFirst(), record + 8, nameBytes);
			UChar *coordinates = record + 8 + nameBytes;
			Bool valid = true;
			for (Int triangle = 0; triangle < surface.triangleSources.GetCount() && valid; ++triangle)
			{
				const auto& source = surface.triangleSources[triangle];
				if (source.polygon >= UInt32(mesh->GetPolygonCount()))
					return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "UVW source topology changed during capture."_s);
				UVWStruct uv;
				UVWTag::Get(handle, Int32(source.polygon), uv);
				const Vector corners[4] = { uv.a, uv.b, uv.c, uv.d };
				for (Int32 corner = 0; corner < 3; ++corner)
				{
					const Vector& value = corners[source.corners[corner]];
					const float u = float(value.x), v = float(value.y);
					if (!delta::Finite(u) || !delta::Finite(v))
					{
						valid = false;
						break;
					}
					delta::WF(coordinates + triangle * 24 + corner * 8, u);
					delta::WF(coordinates + triangle * 24 + corner * 8 + 4, v);
				}
			}
			if (!valid)
			{
				bytes.Resize(start) iferr_return;
				GePrint(String("Cinecycles: non-finite UVW map ignored on '") + mesh->GetName() + String("'."));
				continue;
			}
			++maps;
		}
		Put32(bytes.GetFirst() + 16, maps);
		if (!delta::ValidUv(bytes.GetFirst(), unsigned(bytes.GetCount())))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid captured UVW attributes."_s);
		Add({ surface.id, delta::Mesh, delta::kUvField }, bytes.GetFirst(), bytes.GetCount()) iferr_return;
		surface.uvStamp = stamp;
		surface.uvInitialized = true;
		return maxon::OK;
	}
	Inherited Inheritance(BaseObject *object) const
	{
		Inherited state;
		Bool foundVisibility = false, foundMaterial = false;
		for (BaseObject *parent = object; parent; parent = parent->GetUp())
		{
			const Int32 mode = parent->GetRenderMode();
			if (!foundVisibility && mode != MODE_UNDEF)
			{
				state.visible = mode == MODE_ON;
				foundVisibility = true;
			}
			const LayerData *layer = parent->GetLayerData(document);
			if (layer && !layer->render)
				state.excluded = true;
			if (BaseTag *tag = parent->GetTag(kCinecyclesObjectTagId))
				state.excluded = state.excluded || (tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED) &&
																						tag->GetDataInstanceRef().GetBool(CC_OBJECT_EXCLUDE));
			if (!foundMaterial)
				for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
					if (tag->IsInstanceOf(Ttexture) && !lux::Text(*tag, TEXTURETAG_RESTRICTION).IsPopulated() &&
							static_cast<TextureTag *>(tag)->GetMaterial())
					{
						state.material = static_cast<TextureTag *>(tag)->GetMaterial();
						foundMaterial = true;
					}
		}
		return state;
	}
	maxon::Result<void> Geometry(Surface& surface, PolygonObject *mesh, const Inherited& inheritance)
	{
		iferr_scope;
		Exporter exporter;
		exporter.document = document;
		exporter.ocio = ocio;
		exporter.renderInit.Init(document);
		exporter.stableSlots = true;
		exporter.readonly = true;
		exporter.includeHidden = true;
		exporter.recordTriangleSources = true;
		Inherited state = inheritance;
		if (!exporter.Do(&state, mesh, Matrix(), false))
		{
			error = exporter.error;
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		const Int points = exporter.points.GetCount(), faces = exporter.triangles.GetCount();
		if (exporter.triangleSources.GetCount() != faces)
			return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Triangle/UVW corner map is incomplete."_s);
		if (!points || !faces)
		{
			surface.renderable = false;
			Word(delta::Object, surface.id, 0, 0) iferr_return;
			return maxon::OK;
		}
		maxon::BaseArray<UInt64> slots;
		for (BaseMaterial *material : exporter.materialSources)
		{
			const UInt64 id = MaterialId(material) iferr_return;
			slots.Append(id) iferr_return;
		}
		Bytes bytes;
		bytes.Resize(16 + points * 12 + faces * 60) iferr_return;
		UChar *data = bytes.GetFirst();
		ClearMem(data, bytes.GetCount());
		Put32(data, UInt32(points));
		Put32(data + 4, UInt32(faces));
		for (Int i = 0; i < points; ++i)
			PutVector(data + 16 + i * 12, exporter.points[i]);
		const Int indices = 16 + points * 12, shading = indices + faces * 12;
		for (Int i = 0; i < faces; ++i)
		{
			const Triangle& tri = exporter.triangles[i];
			UChar *record = data + indices + i * 12;
			Put32(record, tri.a);
			Put32(record + 4, tri.b);
			Put32(record + 8, tri.c);
			record = data + shading + i * 48;
			delta::W64(record, slots[exporter.shading[i].material]);
			Put32(record + 8, exporter.shading[i].smooth ? 1 : 0);
			for (Int32 j = 0; j < 3; ++j)
				PutVector(record + 12 + j * 12, exporter.shading[i].normals[j]);
		}
		delta::W64(data + 8, delta::Hash(data + indices, unsigned(faces * 12), delta::Hash(data, 8)));
		Add({ surface.id, delta::Mesh, 1 }, data, bytes.GetCount()) iferr_return;
		surface.topology = delta::R64(data + 8);
		surface.triangleSources.Reset();
		for (const auto& source : exporter.triangleSources)
			surface.triangleSources.Append(source) iferr_return;
		surface.uvInitialized = false;
		++stats.geometry;
		surface.bindings.Reset();
		for (UInt64 id : slots)
			surface.bindings.Append(id) iferr_return;
		surface.renderable = true;
		return maxon::OK;
	}
	maxon::Result<void> SurfaceNode(Root& root,
																	PolygonObject *mesh,
																	const Matrix& matrix,
																	const String& path,
																	const Inherited& inheritance,
																	Bool forceGeometry)
	{
		iferr_scope;
		Surface *surface = nullptr;
		for (auto& candidate : root.surfaces)
			if (candidate.path == path)
			{
				surface = &candidate;
				break;
			}
		if (!surface)
		{
			Surface& item = root.surfaces.Append() iferr_return;
			item.path = path;
			item.type = mesh->GetType();
			item.id = path == String("source") ? root.id : nextId++;
			surface = &item;
		}
		if (surface->initialized && surface->matrix != matrix)
			root.lastChange = GetTickCount64();
		const UInt32 dirty = mesh->GetDirty(DIRTYFLAGS::DATA);
		const UInt64 tagStamp = Tags(mesh);
		if (!surface->initialized || forceGeometry || mesh != surface->identity || dirty != surface->dirty ||
				tagStamp != surface->tags || mesh->GetPointCount() != surface->points ||
				mesh->GetPolygonCount() != surface->faces)
			Geometry(*surface, mesh, inheritance) iferr_return;
		if (surface->renderable)
			UvFields(*surface, mesh) iferr_return;
		Word(delta::Object, surface->id, 0, surface->renderable ? 1 : 0) iferr_return;
		if (!surface->initialized || matrix != surface->matrix)
			MatrixField(surface->id, matrix) iferr_return;
		Word(delta::Object, surface->id, 2, inheritance.visible && !inheritance.excluded ? 1 : 0) iferr_return;
		surface->identity = mesh;
		surface->dirty = dirty;
		surface->tags = tagStamp;
		surface->points = mesh->GetPointCount();
		surface->faces = mesh->GetPolygonCount();
		surface->matrix = matrix;
		surface->initialized = true;
		return maxon::OK;
	}
	maxon::Result<void> CacheTree(Root& root,
																BaseObject *first,
																const Matrix& parent,
																const String& prefix,
																const Inherited& inheritance,
																UInt64& signature,
																Bool forceGeometry,
																Bool layoutOnly = false)
	{
		iferr_scope;
		Int32 index = 0;
		for (BaseObject *object = first; object; object = object->GetNext(), ++index)
		{
			const String path = prefix + String("/") + String::IntToString(index);
			const Matrix world = parent * object->GetMl();
			const UInt32 type = UInt32(object->GetType());
			BaseObject *cache = object->GetDeformCache();
			const Bool deform = cache != nullptr;
			if (!cache)
				cache = object->GetCache();
			if (cache)
			{
				CacheTree(root,
									cache,
									world,
									path + String(deform ? "/d" : "/c"),
									inheritance,
									signature,
									forceGeometry,
									layoutOnly) iferr_return;
			}
			else if (object->IsInstanceOf(Opolygon) && !object->GetBit(BIT_CONTROLOBJECT))
			{
				// IDs belong to evaluated polygon paths. A service wrapper's type
				// can change without changing any renderer entity.
				signature = (signature ^ UInt64(type)) * 1099511628211ull;
				signature = (signature ^ UInt64(path.GetHashCode())) * 1099511628211ull;
				if (!layoutOnly)
					SurfaceNode(root, static_cast<PolygonObject *>(object), world, path, inheritance, forceGeometry)
						iferr_return;
			}
			if (object->GetDown())
				CacheTree(root,
									object->GetDown(),
									world,
									path + String("/child"),
									inheritance,
									signature,
									forceGeometry,
									layoutOnly) iferr_return;
		}
		return maxon::OK;
	}
	maxon::Result<void> LightFields(BaseObject *light, UInt64 id, const Inherited& inheritance)
	{
		iferr_scope;
		Exporter exporter;
		exporter.document = document;
		exporter.ocio = ocio;
		exporter.renderInit.Init(document);
		exporter.readonly = true;
		exporter.includeHidden = true;
		Inherited state = inheritance;
		if (!exporter.Do(&state, light, light->GetMg(), false) || exporter.lights.GetCount() != 1)
		{
			error = exporter.error.IsPopulated() ? exporter.error : String("Light is not supported by Cycles.");
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		PointLight value = exporter.lights[0];
		if (!inheritance.visible || inheritance.excluded || !light->GetDeformMode() ||
				lux::Integer(*light, LIGHT_NOLIGHTRADIATION))
			value.strength = Vector(0);
		UChar record[84];
		WriteLight(record, value);
		Word(delta::Light, id, 0, 1) iferr_return;
		const Int32 offsets[11] = { 0, 12, 24, 28, 32, 44, 56, 68, 72, 76, 80 };
		for (UInt32 i = 0; i < 11; ++i)
			Add({ id, delta::Light, i + 1 }, record + offsets[i], delta::ScalarSize(delta::Light, i + 1))
				iferr_return;
		return maxon::OK;
	}
	maxon::Result<void> CheckRoot(Root& root)
	{
		iferr_scope;
		BaseObject *object = static_cast<BaseObject *>(root.link->GetLink(document));
		if (!object || !root.active)
			return maxon::OK;
		const UInt64 tagStamp = Tags(object);
		const UInt32 data = object->GetDirty(DIRTYFLAGS::DATA);
		Bool forceGeometry = !root.initialized || tagStamp != root.tags || data != root.dirty;
		for (const auto& material : materials)
			if (!material.link->GetLink(document))
				for (const auto& surface : root.surfaces)
					for (UInt64 id : surface.bindings)
						forceGeometry = forceGeometry || id == material.id;
		const Inherited inheritance = Inheritance(object);
		const UInt64 now = GetTickCount64();
		root.lastCheck = now;
		++stats.checked;
		if (object->IsInstanceOf(Olight))
		{
			LightFields(object, root.id, inheritance) iferr_return;
			root.lightOn = inheritance.visible && !inheritance.excluded && object->GetDeformMode() &&
										 !lux::Integer(*object, LIGHT_NOLIGHTRADIATION);
		}
		else if (!object->IsInstanceOf(Ocamera) && !object->IsInstanceOf(Ostage))
		{
			UInt64 signature = 14695981039346656037ull;
			BaseObject *cache = object->GetDeformCache();
			const Bool deform = cache != nullptr;
			if (!cache)
				cache = object->GetCache();
			if (!cache && root.initialized && !root.surfaces.IsEmpty() && root.surfaces[0].path != String("source"))
			{
				if (!root.missingCacheSince)
					root.missingCacheSince = now;
				if (now - root.missingCacheSince > 750)
				{
					error = "Evaluated cache is unavailable; Reload Scene is required."_s;
					return maxon::IllegalStateError(MAXON_SOURCE_LOCATION);
				}
				return maxon::OK;
			}
			root.missingCacheSince = 0;
			if (cache)
			{
				// Check entity layout before exporting/publishing any replacement
				// mesh. Never guess IDs after a genuine generated-path change.
				CacheTree(root,
									cache,
									object->GetMg(),
									String(deform ? "d" : "c"),
									inheritance,
									signature,
									forceGeometry,
									true) iferr_return;
				if (root.initialized && root.signature != signature)
				{
					error = String("Generated polygon paths changed: ") + object->GetName();
					return maxon::IllegalStateError(MAXON_SOURCE_LOCATION);
				}
				signature = 14695981039346656037ull;
				CacheTree(
					root, cache, object->GetMg(), String(deform ? "d" : "c"), inheritance, signature, forceGeometry)
					iferr_return;
			}
			else if (object->IsInstanceOf(Opolygon) && !object->GetBit(BIT_CONTROLOBJECT))
			{
				SurfaceNode(
					root, static_cast<PolygonObject *>(object), object->GetMg(), "source"_s, inheritance, forceGeometry)
					iferr_return;
			}
			else if (object->GetInfo() & OBJECT_GENERATOR)
				return maxon::OK; // Cache not evaluated yet; retry a later Draw/Timer, never export the whole scene.
			if (root.initialized && root.signature != signature)
			{
				error = String("Generated cache structure changed: ") + object->GetName();
				return maxon::IllegalStateError(MAXON_SOURCE_LOCATION);
			}
			root.signature = signature;
		}
		if (forceGeometry)
			root.lastChange = now;
		if (now - root.lastChange < 1000 && !root.recentQueued)
		{
			recentRoots.Append(root.index) iferr_return;
			root.recentQueued = true;
		}
		root.tags = tagStamp;
		root.dirty = data;
		root.cacheDirty = object->GetDirty(DIRTYFLAGS::CACHE);
		root.initialized = true;
		return maxon::OK;
	}
	maxon::Result<void> Structure()
	{
		iferr_scope;
		for (auto& root : roots)
			root.seen = false;
		for (BaseObject *object = document->GetFirstObject(); object; object = NextObject(object))
		{
			Int index = -1;
			if (Int *old = rootLookup.FindValue(object))
				if (roots[*old].link->GetLink(document) == object)
					index = *old;
			if (index < 0)
			{
				index = roots.GetCount();
				Root& root = roots.Append() iferr_return;
				root.link = BaseLink::Alloc();
				if (!root.link)
					return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
				root.link->SetLink(object);
				root.id = nextId++;
				root.index = index;
				root.dynamic = object->GetFirstCTrack() != nullptr;
				root.light = object->IsInstanceOf(Olight);
				for (BaseTag *tag = object->GetFirstTag(); tag; tag = tag->GetNext())
					root.dynamic = root.dynamic || (tag->GetInfo() & TAG_EXPRESSION) != 0;
				rootLookup.Insert(object, index) iferr_return;
				if (root.dynamic)
					dynamicRoots.Append(index) iferr_return;
				if (root.light)
					lightRoots.Append(index) iferr_return;
			}
			roots[index].seen = true;
			roots[index].active = true;
		}
		for (auto& root : roots)
			if (!root.seen && root.active)
			{
				for (const auto& surface : root.surfaces)
					Word(delta::Object, surface.id, 0, 0) iferr_return;
				if (root.light)
					Word(delta::Light, root.id, 0, 0) iferr_return;
				root.active = false;
			}
		// Track/expression membership can change after IPR starts. Also include
		// descendants driven by an animated parent; their own MATRIX dirty flag
		// need not change even though their world transform does.
		dynamicRoots.Reset();
		for (Int index = 0; index < roots.GetCount(); ++index)
		{
			auto& root = roots[index];
			root.dynamic = false;
			if (!root.active)
				continue;
			for (BaseObject *parent = static_cast<BaseObject *>(root.link->GetLink(document)); parent;
					 parent = parent->GetUp())
			{
				root.dynamic = root.dynamic || parent->GetFirstCTrack() != nullptr;
				for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
					root.dynamic = root.dynamic || (tag->GetInfo() & TAG_EXPRESSION) != 0;
			}
			if (root.dynamic)
				dynamicRoots.Append(index) iferr_return;
		}
		for (BaseMaterial *material = document->GetFirstMaterial(); material; material = material->GetNext())
			MaterialId(material) iferr_return;
		// Material deletion is emitted after affected assignment patches are captured.
		lastStructure = GetTickCount64();
		hierarchyDirty = document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::MATERIAL);
		return maxon::OK;
	}
	maxon::Result<void> CameraFields()
	{
		iferr_scope;
		UChar values[56];
		UInt64 identity = 0;
		if (!ReadPreviewCameraState(document, width, height, values, identity, finalCamera))
		{
			error = "Selected camera cannot be translated."_s;
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		if (!initialized || identity != cameraIdentity || memcmp(values, camera, 56) != 0)
		{
			Word(delta::Camera, 1, 0, 1) iferr_return;
			Add({ 1, delta::Camera, 1 }, values, 48) iferr_return;
			Add({ 1, delta::Camera, 2 }, values + 48, 4) iferr_return;
			Add({ 1, delta::Camera, 3 }, values + 52, 4) iferr_return;
			CopyMem(values, camera, 56);
			cameraIdentity = identity;
		}
		CameraObject *source = RenderCamera(document, finalCamera);
		Int32 viewIndex = -1;
		for (Int32 i = 0; i < document->GetBaseDrawCount(); ++i)
			if (document->GetBaseDraw(i) == document->GetRenderBaseDraw())
				viewIndex = i;
		cameraLabel = String(finalCamera ? "Final Camera: " : "Render View: ") + source->GetName() +
									String(" | view ") + String::IntToString(viewIndex + 1);
		// Preserve the existing camera-following fallback without moving authored lights.
		Bool authored = false;
		for (Int index : lightRoots)
			authored = authored || (roots[index].active && roots[index].lightOn);
		PointLight light;
		light.position =
			authored ? Vector(0) : Vector(ReadFloat(values + 12), ReadFloat(values + 28), ReadFloat(values + 44));
		light.strength = Vector(authored ? 0 : 100);
		UChar record[84];
		WriteLight(record, light);
		Word(delta::Light, 1, 0, 1) iferr_return;
		const Int32 offsets[11] = { 0, 12, 24, 28, 32, 44, 56, 68, 72, 76, 80 };
		for (UInt32 i = 0; i < 11; ++i)
			Add({ 1, delta::Light, i + 1 }, record + offsets[i], delta::ScalarSize(delta::Light, i + 1))
				iferr_return;
		return maxon::OK;
	}
	Bool Poll(Bool full)
	{
		iferr_scope_handler
		{
			if (!error.IsPopulated())
				error = "Could not capture incremental state."_s;
			return false;
		};
		if (!GeIsMainThread() || !document)
			return false;
		if (!Flush())
			return false;
		if (!referenceOnly && !updates.IsEmpty())
			return true;
		const UInt64 now = GetTickCount64();
		++stats.polls;
		if (full || now - lastStructure >= 500 ||
				hierarchyDirty != document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::MATERIAL))
			Structure() iferr_return;
		CameraFields() iferr_return;
		const UInt32 documentStamp = document->GetHDirty(
			HDIRTYFLAGS::OBJECT | HDIRTYFLAGS::OBJECT_MATRIX | HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::TAG |
			HDIRTYFLAGS::MATERIAL | HDIRTYFLAGS::SHADER | HDIRTYFLAGS::ANIMATION | HDIRTYFLAGS::NBITS);
		const BaseTime time = document->GetTime();
		// Editor camera remains outside this guard. Periodic recovery polling also
		// catches node-graph edits which do not propagate a DATA stamp reliably.
		if (!full && documentStamp == lastDocumentStamp && time == lastTime && dynamicRoots.IsEmpty() &&
				now - lastWalk < 400)
			return Flush();
		lastDocumentStamp = documentStamp;
		lastTime = time;
		lastWalk = now;
		if (full)
		{
			for (auto& root : roots)
				if (root.active)
					CheckRoot(root) iferr_return;
		}
		else
		{
			AutoAlloc<AtomArray> selected;
			if (!selected)
				return false;
			document->GetActiveObjects(*selected, GETACTIVEOBJECTFLAGS::NONE);
			for (Int32 i = 0; i < selected->GetCount(); ++i)
			{
				BaseObject *first = static_cast<BaseObject *>(selected->GetIndex(i));
				BaseObject *object = first;
				while (object)
				{
					if (Int *index = rootLookup.FindValue(object))
						if (roots[*index].active && now - roots[*index].lastCheck >= 80)
							CheckRoot(roots[*index]) iferr_return;
					if (object->GetDown())
						object = object->GetDown();
					else
					{
						while (object != first && !object->GetNext())
							object = object->GetUp();
						if (object == first)
							break;
						object = object->GetNext();
					}
				}
			}
			for (Int index : dynamicRoots)
				if (roots[index].active && now - roots[index].lastCheck >= 80)
					CheckRoot(roots[index]) iferr_return;
			for (Int i = recentRoots.GetCount() - 1; i >= 0; --i)
			{
				auto& root = roots[recentRoots[i]];
				if (!root.active || now - root.lastChange >= 1000)
				{
					root.recentQueued = false;
					recentRoots.Erase(i) iferr_return;
				}
				else if (now - root.lastCheck >= 80)
				{
					CheckRoot(root) iferr_return;
				}
			}
		}
		const UInt64 budgetStart = GetTickCount64();
		Int visited = 0;
		while (visited < roots.GetCount() && GetTickCount64() - budgetStart < 3)
		{
			if (cursor >= roots.GetCount())
			{
				cursor = 0;
				stats.sweepMs = now - cycleStarted;
				cycleStarted = now;
			}
			auto& root = roots[cursor++];
			++visited;
			if (now - root.lastCheck >= 80)
				CheckRoot(root) iferr_return;
		}
		// Graph edits do not reliably increment a native material DATA counter.
		// Each material is re-read periodically, independently of that counter.
		const UInt64 materialsStart = GetTickCount64();
		visited = 0;
		while (visited < materials.GetCount() && (full || GetTickCount64() - materialsStart < 2))
		{
			if (materialCursor >= materials.GetCount())
				materialCursor = 0;
			auto& item = materials[materialCursor++];
			++visited;
			BaseMaterial *material = static_cast<BaseMaterial *>(item.link->GetLink(document));
			if (!material)
			{
				Bool referenced = false;
				for (const auto& root : roots)
					if (root.active)
						for (const auto& surface : root.surfaces)
							for (UInt64 id : surface.bindings)
								referenced = referenced || id == item.id;
				if (!referenced && item.active)
				{
					Word(delta::Material, item.id, 0, 0) iferr_return;
					item.active = false;
				}
				continue;
			}
			const UInt32 dirty = material->GetDirty(DIRTYFLAGS::DATA);
			if (full || !item.initialized || dirty != item.dirty || now - item.lastCheck >= 400)
			{
				MaterialFields(material, item.id) iferr_return;
				item.lastCheck = now;
				item.dirty = dirty;
				item.initialized = true;
			}
		}
		CameraFields() iferr_return;
		initialized = true;
		return Flush();
	}
};

// Host-side gate runs on scratch objects before enabling local geometry. It
// compares .13's baked converter with the SAME SDK normals in local space plus
// an independent inverse-transpose, for all 5 x 3 x 2 agreed cases.
static Bool
IncrementalNormalsGate(String& error)
{
	static Int32 result = 0;
	if (result == 1)
		return true;
	if (result == -1)
	{
		error = "The 30-case SDK normals gate failed; see the console."_s;
		return false;
	}
	result = -1;
	Int32 passed = 0;
	Float worstPosition = 0, worstNormal = 0;
	for (Int32 source = 0; source < 5; ++source)
		for (Int32 mirror = 0; mirror < 3; ++mirror)
			for (Int32 nonuniform = 0; nonuniform < 2; ++nonuniform)
			{
				AutoAlloc<BaseDocument> scratch;
				if (!scratch)
					return false;
				BaseObject *parent = BaseObject::Alloc(Onull);
				PolygonObject *mesh = PolygonObject::Alloc(4, 2);
				if (!parent || !mesh)
				{
					BaseObject::Free(parent);
					if (mesh)
					{
						BaseObject *temp = mesh;
						BaseObject::Free(temp);
					}
					return false;
				}
				scratch->InsertObject(parent, nullptr, nullptr);
				mesh->InsertUnder(parent);
				Vector *vertices = mesh->GetPointW();
				CPolygon *polygons = mesh->GetPolygonW();
				vertices[0] = Vector(-100, 0, 0);
				vertices[1] = Vector(100, 0, 0);
				vertices[2] = Vector(0, 100, 0);
				vertices[3] = Vector(0, 0, 100);
				polygons[0] = CPolygon(0, 1, 2, 2);
				polygons[1] = CPolygon(0, 3, 1, 1);
				if (source == 1 || source == 2 || source == 4)
				{
					BaseTag *phong = mesh->MakeTag(Tphong);
					if (!phong)
						return false;
					phong->GetDataInstanceRef().SetBool(PHONGTAG_PHONG_ANGLELIMIT, true);
					phong->GetDataInstanceRef().SetFloat(PHONGTAG_PHONG_ANGLE, source == 1 ? 3.141592653589793 : 0.35);
				}
				if (source == 3 || source == 4)
				{
					NormalTag *tag = NormalTag::Alloc(2);
					if (!tag)
						return false;
					mesh->InsertTag(tag);
					for (Int32 i = 0; i < 2; ++i)
					{
						const Vector n =
							(CalcFaceNormal(vertices, polygons[i]) + Vector(0.05, 0.03, 0.02)).GetNormalized();
						NormalStruct values;
						values.a = n;
						values.b = n;
						values.c = n;
						values.d = n;
						NormalTag::Set(tag->GetDataAddressW(), i, values);
					}
				}
				Matrix target = HPBToMatrix(Vector(0.25, 0.4, 0.15), ROTATIONORDER::HPB);
				target.sqmat.v1 *= nonuniform ? 1.0 : 1.2;
				target.sqmat.v2 *= nonuniform ? 3.0 : 1.2;
				target.sqmat.v3 *= nonuniform ? 1.0 : 1.2;
				if (mirror)
					target.sqmat.v1 *= -1;
				target.off = Vector(100, 40, 250);
				if (mirror == 2)
				{
					Matrix reflected;
					reflected.sqmat.v1 *= -1;
					parent->SetMl(reflected);
				}
				mesh->SetMg(target);
				mesh->Message(MSG_UPDATE);
				Exporter baked, local;
				baked.document = scratch;
				local.document = scratch;
				baked.renderInit.Init(scratch);
				local.renderInit.Init(scratch);
				baked.readonly = local.readonly = true;
				Inherited a, b;
				if (!baked.Do(&a, mesh, mesh->GetMg(), false) || !local.Do(&b, mesh, Matrix(), false))
				{
					error = "Could not evaluate the SDK normals matrix."_s;
					return false;
				}
				if (baked.points.GetCount() != local.points.GetCount() ||
						baked.triangles.GetCount() != local.triangles.GetCount())
					return false;
				Matrix tfm = mesh->GetMg();
				tfm.off *= kScale;
				const auto normal = (~tfm.sqmat).GetTransposed();
				for (Int i = 0; i < local.points.GetCount(); ++i)
				{
					const Float distance = (tfm * local.points[i] - baked.points[i]).GetLength();
					worstPosition = Max(worstPosition, distance);
					if (distance > 0.000001)
					{
						error = "Local/baked position mismatch in SDK normals gate."_s;
						return false;
					}
				}
				for (Int i = 0; i < local.triangles.GetCount(); ++i)
				{
					const auto& x = baked.shading[i];
					const auto& y = local.shading[i];
					if (x.smooth != y.smooth || x.smooth != (source != 0))
						return false;
					if (!x.smooth)
						continue;
					const auto& bt = baked.triangles[i];
					const auto& lt = local.triangles[i];
					const UInt32 bakedIds[3] = { bt.a, bt.b, bt.c }, localIds[3] = { lt.a, lt.b, lt.c };
					for (Int32 corner = 0; corner < 3; ++corner)
					{
						Int32 corresponding = 0;
						while (corresponding < 3 && localIds[corresponding] != bakedIds[corner])
							++corresponding;
						if (corresponding == 3)
							return false;
						const Vector converted = (normal * y.normals[corresponding]).GetNormalized();
						const Float distance = (converted - x.normals[corner]).GetLength();
						worstNormal = Max(worstNormal, distance);
						if (distance > 0.0002)
						{
							error = "Local/baked corner-normal mismatch; mirror compensation is incorrect."_s;
							return false;
						}
					}
				}
				if (source == 4)
				{
					// Explicit normals win even when the Phong tag is also present.
					NormalStruct explicitNormals;
					NormalTag *tag = static_cast<NormalTag *>(mesh->GetTag(Tnormal));
					NormalTag::Get(tag->GetDataAddressR(), 0, explicitNormals);
					const auto& tri = local.triangles[0];
					const Vector ng =
						Cross(local.points[tri.b] - local.points[tri.a], local.points[tri.c] - local.points[tri.a]);
					const Float sign = Dot(CalcFaceNormal(vertices, polygons[0]), ng) < 0 ? -1.0 : 1.0;
					if ((local.shading[0].normals[0] - Vector(explicitNormals.a).GetNormalized() * sign).GetLength() >
							0.0002)
					{
						error = "NormalTag priority check failed."_s;
						return false;
					}
				}
				++passed;
			}
	result = passed == 30 ? 1 : -1;
	GePrint(String("Cinecycles SDK normals gate: ") + String::IntToString(passed) +
					String("/30; max position error=") + String::FloatToString(worstPosition) +
					String("; max normal error=") + String::FloatToString(worstNormal));
	return result == 1;
}

IncrementalScene *
CreateIncrementalScene(BaseDocument *document,
											 delta::Mailbox& mailbox,
											 Int32 width,
											 Int32 height,
											 Bool finalCamera,
											 OcioConverter *converter,
											 String& error)
{
	if (!IncrementalNormalsGate(error))
		return nullptr;
	IncrementalScene *state = nullptr;
	iferr_scope_handler
	{
		DeleteObj(state);
		error = "Could not allocate the entity registry."_s;
		return nullptr;
	};
	state = NewObjClear(IncrementalScene);
	if (!state)
		return nullptr;
	state->document = document;
	state->mailbox = &mailbox;
	state->width = width;
	state->height = height;
	state->finalCamera = finalCamera;
	state->ocio = converter;
	state->cycleStarted = GetTickCount64();
	state->MaterialFields(nullptr, 1) iferr_return;
	state->Word(delta::Settings, 1, 0, 1) iferr_return;
	state->Word(delta::Settings, 1, 1, 0) iferr_return;
	if (!state->Poll(true) || !state->initialized || !state->updates.IsEmpty())
	{
		error = state->error.IsPopulated() ? state->error : String("Initial state publication did not finish.");
		DeleteObj(state);
		return nullptr;
	}
	return state;
}
void
FreeIncrementalScene(IncrementalScene *& state)
{
	DeleteObj(state);
}
Bool
PollIncrementalScene(IncrementalScene *state,
										 BaseDocument *document,
										 Int32 width,
										 Int32 height,
										 Bool finalCamera,
										 String& error)
{
	if (!state || state->document != document)
	{
		error = "Document identity changed."_s;
		return false;
	}
	state->width = width;
	state->height = height;
	state->finalCamera = finalCamera;
	if (!state->Poll(false))
	{
		error = state->error;
		return false;
	}
	return true;
}
String
IncrementalCameraLabel(const IncrementalScene *state)
{
	return state ? state->cameraLabel : String();
}
IncrementalStats
GetIncrementalStats(const IncrementalScene *state)
{
	return state ? state->stats : IncrementalStats{};
}

Bool
CaptureIncrementalReference(IncrementalScene *live,
														Bool clay,
														Bytes& bytes,
														UInt64& generation,
														String& error)
{
	iferr_scope_handler
	{
		error = "Independent reference capture failed."_s;
		return false;
	};
	if (!live || !GeIsMainThread())
		return false;
	// Explicit debug action may capture all meshes. Routine observation never does.
	if (!live->Poll(true) || !live->updates.IsEmpty())
	{
		error = live->error;
		return false;
	}
	const UInt32 before = live->document->GetHDirty(HDIRTYFLAGS::ALL);
	const BaseTime time = live->document->GetTime();
	generation = live->mailbox->Generation();
	IncrementalScene fresh;
	fresh.document = live->document;
	fresh.ocio = live->ocio;
	fresh.width = live->width;
	fresh.height = live->height;
	fresh.finalCamera = live->finalCamera;
	fresh.referenceOnly = true;
	fresh.nextId = live->nextId;
	for (const auto& original : live->roots)
		if (original.active)
		{
			BaseList2D *source = original.link->GetLink(live->document);
			if (!source)
				continue;
			const Int index = fresh.roots.GetCount();
			auto& root = fresh.roots.Append() iferr_return;
			root.link = BaseLink::Alloc();
			if (!root.link)
				return false;
			root.link->SetLink(source);
			root.id = original.id;
			root.light = original.light;
			root.index = index;
			if (root.light)
				fresh.lightRoots.Append(index) iferr_return;
			fresh.rootLookup.Insert(source, index) iferr_return;
			for (const auto& old : original.surfaces)
			{
				auto& surface = root.surfaces.Append() iferr_return;
				surface.path = old.path;
				surface.id = old.id;
				surface.type = old.type;
			}
		}
	for (const auto& original : live->materials)
		if (original.active)
		{
			BaseList2D *source = original.link->GetLink(live->document);
			if (!source)
				continue;
			const Int index = fresh.materials.GetCount();
			auto& item = fresh.materials.Append() iferr_return;
			item.link = BaseLink::Alloc();
			if (!item.link)
				return false;
			item.link->SetLink(source);
			item.id = original.id;
			fresh.materialLookup.Insert(source, index) iferr_return;
		}
	fresh.MaterialFields(nullptr, 1) iferr_return;
	fresh.Word(delta::Settings, 1, 0, 1) iferr_return;
	fresh.Word(delta::Settings, 1, 1, clay ? 1 : 0) iferr_return;
	if (!fresh.Poll(true))
	{
		error = fresh.error;
		return false;
	}
	if (before != live->document->GetHDirty(HDIRTYFLAGS::ALL) || time != live->document->GetTime() ||
			generation != live->mailbox->Generation())
	{
		error = "Scene changed during reference capture; validation is incomparable. Retry when idle."_s;
		return false;
	}
	// Deduplicate field updates without copying mesh payloads again.
	maxon::HashMap<UInt64, Int> latest;
	for (Int i = 0; i < fresh.updates.GetCount(); ++i)
	{
		const auto key = fresh.updates[i].key;
		const UInt64 packed = (key.id << 24) | (UInt64(key.kind) << 16) | key.field;
		latest.Insert(packed, i) iferr_return;
	}
	Int size = delta::kHeader;
	for (const auto& entry : latest)
		size += delta::kOperation + fresh.updates[entry.GetValue()].data.GetCount();
	bytes.Resize(size) iferr_return;
	UChar *p = bytes.GetFirst();
	ClearMem(p, size);
	Put32(p + 8, UInt32(fresh.width));
	Put32(p + 12, UInt32(fresh.height));
	Put32(p + 16, 1);
	Put32(p + 24, delta::kMagic);
	Put32(p + 56, UInt32(latest.GetCount()));
	Int cursor = delta::kHeader;
	for (const auto& entry : latest)
	{
		const auto& update = fresh.updates[entry.GetValue()];
		Put32(p + cursor, update.key.kind | (update.key.field << 16));
		Put32(p + cursor + 4, UInt32(update.data.GetCount()));
		delta::W64(p + cursor + 8, update.key.id);
		cursor += delta::kOperation;
		CopyMem(update.data.GetFirst(), p + cursor, update.data.GetCount());
		cursor += update.data.GetCount();
	}
	return true;
}
