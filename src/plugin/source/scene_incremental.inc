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
	struct BindingIdentity
	{
		BaseLink *tag = nullptr, *owner = nullptr;
		UInt64 id = 0, material = 1;
		String key, uvDiagnostic;
		Bool native = false;
		Int32 cacheDepth = 0, cacheOrdinal = 0;
        Bytes projectedUv;
        UInt64 projectionKey = 0, projectionWarning = 0;
        Bool projectionActive = false;
        Int32 axisMode = 0; // AxisMode of the last data capture; the motion refresh only re-reads what can move.
	};
	struct Surface
	{
		String path;
		UInt64 id = 0;
		BaseObject *identity = nullptr; // Compared only after fresh cache traversal.
		UInt32 dirty = 0, cacheDirty = 0;
		UInt64 tags = 0;
		Int32 type = 0, points = 0, faces = 0;
		Matrix matrix;
		Bool initialized = false;
		Bool renderable = false, transformUnavailable = false;
		UInt64 arrayHash = 0; // Object field 11 last queued, 0 = none.
		UInt64 chainStamp = 0;
		UInt64 contentKey = 0; // Pointer-free identity of the mesh, tags and material; 0 = not shareable.
		Bool objectPublished = false; // objectState holds the Object fields last queued for this surface.
		UChar objectState[44]{};
		UInt64 linkSent = 0; // Object field kLinkObjectField last queued (receiver | blocker << 32); worker default 0.
		maxon::BaseArray<UInt64> bindings;
		maxon::BaseArray<TriangleSource> triangleSources;
		UInt64 topology = 0, uvStamp = 0;
		Bool uvInitialized = false;
		UInt64 attributeStamp = 0; // Mesh field 8 (Vertex Color / Vertex Map) inputs last published
		Bool attributeInitialized = false, attributePublished = false;
		UInt64 subdivisionStamp = 0; // G3b: Mesh field 7 settings + topology last published
		Bool subdivisionInitialized = false, subdivisionPublished = false;
		UInt64 validUvs = 0, assignmentStamp = 0, metadataHash = 0;
		Bool assignmentsInitialized = false, metadataInitialized = false;
		maxon::BaseArray<BindingIdentity> assignments;
		maxon::BaseArray<Int> usedAssignments;
		// M15: per slot, the slot drawn beneath it (kNoSlot = none) and the slot's wire id. A slot
		// without anything beneath carries its binding id; a stack derives a distinct one.
		maxon::BaseArray<UInt32> usedUnder;
		maxon::BaseArray<UInt64> slotIds;
		Bytes bindingMetadata, nativeUvs;
		String uvAudit; // Owned capture facts; never source pointers or guessed UVs.
        UInt64 geometryHash = 0, publishedUvHash = 0;
        UInt64 inputHash = 0; // Content hash of SDK mesh inputs taken before Exporter.Do; 0 = unknown.
        Bool uvPublished = false;
		UInt32 warningFlags = 0;
		// G1: owner surface id whose Mesh fields this surface instances (0 = owns its Mesh fields).
		UInt64 source = 0;
		BaseMaterial *inheritedMaterial = nullptr; // Compared only, never dereferenced.
		Bool worldDependent = false; // Sticky: inherited native binding axes depend on the world matrix.
	};
	struct LightState
	{
		Bool skipped = false, pending=false, haveLight=false, haveLightGroup=false;
		UInt32 lightGroup = 0; // extra::NameHash, Light field 16
        PointLight captured;
        String image,ies;
        maxon::BaseArray<MaterialImagePath> paths;
		String reason, readerAudit, translationAudit, warningAudit, resourceAudit;
		FeedbackContext context, resources;
	};
	struct GeneratedLight
	{
		String path;
		UInt64 id = 0;
		UChar record[84]{};
		LightState lightState;
		Bool seen = false, active = true, on = false, initialized = false;
	};
	struct Root
	{
		BaseLink *link = nullptr;
		UInt64 id = 0;
		Int index = 0;
		LightState lightState;
		Bool recentQueued = false, lightOn = false;
		maxon::BaseArray<Surface> surfaces;
		maxon::HashMap<String, Int> surfaceLookup; // Surface path -> index in surfaces.
		UInt64 largeStamp = 0, dataCostUs = 0; // Large generated roots: last visited state and cost of a full visit.
		maxon::HashMap<UInt64, Int> contentOwners; // contentKey -> surface index of the mesh owner (IPR only).
		Int placed = 0; // Array placements published by the last visit.
		Bool perPlacement = false; // Sticky: bindings depend on the placement, so arrays cannot be used.
		Int surfaceCursor = 0; // Traversal order is stable: the next visit usually wants the next surface.
		maxon::BaseArray<GeneratedLight> generatedLights;
		maxon::HashMap<String, Int> lightLookup;
		maxon::HashMap<const BaseObject *, Int> prototypes; // G1: polygon -> owner surface index (this root only)
		Bool moDataLights = false, generatedPresent = false, generatedOn = false, lightRegistryRegistered = false;
		String lightDiagnostic;
        Bool curveKnown=false,curveOn=false;
        UInt64 curveBytes=0,curveHash=0,curveMaterial=0,curveStamp=0;
        Matrix curveLocal;
        const SplineObject* curveIdentity=nullptr; // Compare only after fresh main-thread lookup.
        Bool particleKnown = false, particleOn = false;
        UInt64 particleBytes = 0;
        String particleWarning;
        String curveWarning;FeedbackContext curveContext;
        Bool volumeKnown=false,volumeOn=false;
        UInt64 volumeBytes=0,volumeHash=0,volumeMaterial=0,volumeStamp=0;
        String volumeWarning;FeedbackContext volumeContext;
        FeedbackContext particleContext;
		UInt64 signature = 0, tags = 0, lastCheck = 0, lastChange = 0, missingCacheSince = 0;
		UInt64 dataStamp = 0, lastMotionCheck = 0, lastDataCheck = 0, motionCostUs = 0;
		UInt32 dirty = 0, cacheDirty = 0;
		UInt32 layoutKind = 0; // none, native polygon, generated cache, deform cache
		UChar category = 0; // Live-update category set by CheckRoot: 0 always live (camera/light/unknown), 1 geometry, 2 particles/instances
		// Light linking (LinkingPass): receiver set of this geometry root; for a light root the membership
		// mask last queued (all ones = reaches every object).
		UInt32 receiverSet = 0;
		UInt64 lightMembership = ~UInt64(0);
		Bool initialized = false, seen = false, active = true, dynamic = false, light = false, waitingCache = false;
	};
	struct MaterialSource
	{
		BaseLink *link = nullptr;
		UInt64 id = 0, lastCheck = 0, graphStamp = 0;
		UInt64 checkedPass = 0, imageRevision = 0;
		UInt32 dirty = 0;
		Bool hasGraph = false;
		Bool initialized = false, active = true, placeholder = false, deferred = false, imagePending = false;
		Bool timeDependent = false; // Image sequence: re-capture when the document frame changes.
		Int frame = 0;
		String warning;
	};
	BaseDocument *document = nullptr;
	delta::Mailbox *mailbox = nullptr;
	OcioConverter *ocio = nullptr; // Main-thread converter owned by Preview.
	maxon::BaseArray<Root> roots;
	maxon::BaseArray<Int> dynamicRoots, recentRoots, lightRoots, generatedLightRoots;
	UInt32 lastDocumentStamp = 0;
	BaseTime lastTime;
	UInt64 lastWalk = 0, lastMotionSweep = 0;
	UInt64 auditMs = 500; // Recovery audit period; the dialog stretches it while the scene is idle.
	maxon::BaseArray<MaterialSource> materials;
	maxon::BaseArray<MaterialImagePath> imagePaths; // One resolver cache per IPR epoch, no repeated filesystem lookup during polling.
	maxon::HashMap<BaseList2D *, Int> rootLookup, materialLookup;
	maxon::BaseArray<Update> updates;
	UInt64 nextId = 2, lastStructure = 0, cycleStarted = 0;
	Int instanceDepth = 0; // G1: >0 while walking an Instance reference (lights come from LightReference).
	UInt64 materialPass = 0, materialImageRevision = 0;
	Bool pollingMaterials = false;
	Int sweepTranslations = 0; // Recovery-sweep re-translations in the current material pass.
	Bool captureTimeDependent = false; // Last BuildMaterialFields graph plays an image sequence.
	Int DocumentFrame() const { return document ? Int(document->GetTime().GetFrame(document->GetFps())) : 0; }
	UInt32 hierarchyDirty = 0;
	UChar policyGeometry = 0, policyInstances = 0, policyMaterials = 0; // 0 Live, 1 On Release, 2 Manual
	Bool interacting = false;
	// A deferred root keeps its last result; it is read again once the policy allows it. Never applies to the first
	// capture, a full/forced capture (Reload) or categories left Live.
	Bool Deferred(const Root& root) const
	{
		if (forceDataCapture || !initialized || !root.initialized)
			return false;
		const UChar policy = root.category == 2 ? policyInstances : (root.category == 1 ? policyGeometry : UChar(0));
		return policy == 2 || (policy == 1 && interacting);
	}
	Bool MaterialsDeferred() const
	{
		// A drag edits geometry; the material pass waits for the next regular poll.
		if (::cinecycles::MoveEvaluationFlag() && initialized)
			return true;
		if (forceDataCapture || !initialized || stats.pendingImages)
			return false;
		return policyMaterials == 2 || (policyMaterials == 1 && interacting);
	}
	Int cursor = 0, materialCursor = 0, motionCursor = 0, dynamicCursor = 0, motionDynamicCursor = 0;
	static constexpr UInt64 kDynamicSliceMs = 6; // Per-poll budget for animated/simulated roots.
	Bool motionOnly = false, viewsStopped = false, forceDataCapture = false;
	Bool initialized = false, finalCamera = false, referenceOnly = false, clay = false, offline = false;
 UChar renderSettingsBytes[render::kBytes]{}; Bool haveRenderSettings=false;
 UInt64 iprPasses=0; Bool haveIprPasses=false; // IPR AOV mask: published once with the first revision, fixed per session
 UChar iprWindow[render::kJobBytes]{}; Bool hasIprWindow=false, haveIprWindow=false; // IPR region (render::kJobField): once per session, restart on change
 extra::Spec extraSpec; Bool haveExtraSpec=false; // Light Group / Puzzle Matte planes: published once, fixed per session
 Bool motionCaptured=false;
 // Final scene staging (delta::kPartial): records of the last capture in send order; parts are built lazily.
 maxon::BaseArray<Int> finalOrder; Int finalCursor=0; Bytes finalPart; UInt32 finalSamples=0,finalDevice=0,finalWidth=0,finalHeight=0;
 maxon::HashMap<UInt64,UInt32> motionFlags; // Final only: entity id -> 1 transform blur, 2 deformation blur (Cyclex Object tag)
	Int32 width = 0, height = 0;
	UChar camera[kPreviewCameraBytes]{};
	UInt64 cameraIdentity = 0;
	String cameraLabel;
	IncrementalStats stats;
	String error, materialDiagnostics;
	UInt32 flushFailures = 0;
	BaseTag *compositingDefaults = nullptr;
	maxon::BaseArray<BaseLink *> warnedCompositing;
	maxon::BaseArray<BaseLink *> warnedMoInstance;

	~IncrementalScene()
	{
		for (auto& root : roots)
		{
			BaseLink::Free(root.link);
			for (auto& surface : root.surfaces)
				for (auto& binding : surface.assignments)
				{
					BaseLink::Free(binding.tag);
					BaseLink::Free(binding.owner);
				}
		}
		for (auto& material : materials)
			BaseLink::Free(material.link);
		for (auto *link : warnedCompositing) BaseLink::Free(link);
		for (auto *link : warnedMoInstance) BaseLink::Free(link);
		BaseTag::Free(compositingDefaults);
	}
    void DiagnosticEntity(UInt64 id,BaseObject *object,const String& suffix=String())
    {
        if(referenceOnly || motionOnly || !::cinecycles::CaptureContext() || !object)return;
        String path=object->GetName();
        BaseObject *parent=AssignmentParent(object);
        for(Int depth=0;parent && depth<64;++depth,parent=AssignmentParent(parent))
            path=parent->GetName()+String("/")+path;
        FeedbackEntity(mailbox?mailbox->Epoch():(offline?1:0),id,path+(suffix.IsEmpty()?String():String(" / ")+suffix));
    }
	void CaptureFailure(const String& stage, const String& cause, BaseObject *object = nullptr,
		UInt64 id = 0, BaseMaterial *material = nullptr, BaseTag *tag = nullptr)
	{
		// Error-only main-thread context: no extra hierarchy/parameter polling.
		String context = String("stage=") + stage + String(" entity=") + String::IntToString(Int64(id));
		if (object)
		{
			String path = object->GetName();
			BaseObject *parent = object->GetUp();
			for (Int depth = 0; parent && depth < 64; ++depth, parent = parent->GetUp())
				path = parent->GetName() + String("/") + path;
			context += String(" object='") + path + String("' type=") + String::IntToString(object->GetType());
		}
		if (material)
			context += String(" material='") + material->GetName() + String("' type=") + String::IntToString(material->GetType());
		if (tag)
		{
			context += String(" tag='") + tag->GetName() + String("' type=") + String::IntToString(tag->GetType());
			if (tag->IsInstanceOf(Ttexture))
			{
				const Int32 reals[] = { TEXTURETAG_OFFSETX, TEXTURETAG_OFFSETY, TEXTURETAG_LENGTHX,
					TEXTURETAG_LENGTHY, TEXTURETAG_TILESX, TEXTURETAG_TILESY };
				for (Int32 parameter : reals)
					context += String(" param[") + String::IntToString(parameter) + String("]=") + String::FloatToString(lux::Real(*tag, parameter));
				const Int32 integers[] = { TEXTURETAG_PROJECTION, TEXTURETAG_TILE, TEXTURETAG_SEAMLESS, TEXTURETAG_MIX, TEXTURETAG_SIDE };
				for (Int32 parameter : integers)
					context += String(" param[") + String::IntToString(parameter) + String("]=") + String::IntToString(lux::Integer(*tag, parameter));
			}
		}
		if (error.IsEmpty())
			error = cause;
		else if (cause.IsPopulated())
		{
			Int32 position = 0;
			if (!error.FindFirst(cause, &position)) error += String("\n") + cause;
		}
		error += String("\nwhile ") + context;
	}
	static maxon::Result<void> AppendField(maxon::BaseArray<Update>& target,
		delta::Key key, const UChar *data, Int size)
	{
		iferr_scope;
		// Complete the payload before exposing even a draft field.
		Update update;
		update.key = key;
		update.data.Resize(size) iferr_return;
		CopyMem(data, update.data.GetFirst(), size);
		target.Append(std::move(update)) iferr_return;
		return maxon::OK;
	}
	maxon::Result<void> Add(delta::Key key, const UChar *data, Int size)
	{
		loadBytes += UInt64(size);
		return AppendField(updates, key, data, size);
	}
	// A scene read blocks the main thread. Once it lasts longer than half a second the Cinema status bar
	// shows the progress, Esc cancels it, and it stops before the machine runs out of memory.
	Bool loading = false, loadShown = false;
	UInt64 loadStarted = 0, loadTick = 0, loadBytes = 0, loadMeshes = 0;
	Int loadRoot = 0, loadRoots = 1, loadDone = 0, loadTotal = 0;
	String loadName, loadFailure;
	static Bool EscapePressed() // Also reports a press since the previous call.
	{
#if defined(_WIN32)
		const Bool pressed = (GetAsyncKeyState(VK_ESCAPE) & 0x8001) != 0;
		DWORD process = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &process);
		return pressed && process == GetCurrentProcessId();
#else
		BaseContainer state;
		return GetInputState(BFM_INPUT_KEYBOARD, KEY_ESC, state) && state.GetInt32(BFM_INPUT_VALUE) == 1;
#endif
	}
	static UInt64 FreeMemory()
	{
#if defined(_WIN32)
		MEMORYSTATUSEX status;
		status.dwLength = sizeof(status);
		return GlobalMemoryStatusEx(&status) ? UInt64(status.ullAvailPhys) : ~UInt64(0);
#else
		return ~UInt64(0);
#endif
	}
	void BeginLoad()
	{
		loading = !offline && !referenceOnly && ::cinecycles::CaptureContext();
		loadShown = false;
		loadStarted = loadTick = GetTickCount64();
		loadBytes = loadMeshes = 0;
		loadRoot = loadDone = loadTotal = 0;
		loadRoots = 1;
		loadName = String();
		loadFailure = String();
		if (loading) EscapePressed(); // Forget an earlier press.
	}
	void EndLoad()
	{
		if (loadShown) StatusClear();
		loading = loadShown = false;
	}
	maxon::Result<void> LoadTick()
	{
		if (!loading) return maxon::OK;
		const UInt64 now = GetTickCount64();
		if (now - loadTick < 100 || now - loadStarted < 500) return maxon::OK;
		loadTick = now;
#if defined(_WIN32)
		// Keeps Windows from replacing the window with a "not responding" ghost, which would hide the status
		// bar and take the keyboard focus. Nothing is removed and no sent message is dispatched.
		MSG message;
		PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE | PM_QS_INPUT);
#endif
		const Float inside = loadTotal > 0 ? ClampValue(Float(loadDone) / Float(loadTotal), 0.0, 1.0) : 0.0;
		const Float done = ClampValue((Float(loadRoot) + inside) / Float(Max(loadRoots, Int(1))), 0.0, 1.0);
		StatusSetText(String("Cyclex: reading '") + loadName + String("', ") + String::IntToString(Int64(loadMeshes)) +
			String(" meshes and instances, ") + String::IntToString(Int64(loadBytes >> 20)) + String(" MB. Press Esc to cancel."));
		StatusSetBar(Int32(done * 100));
		loadShown = true;
		if (EscapePressed())
			loadFailure = "Scene loading cancelled with Esc."_s;
		// The captured data is copied again for the transport and the worker.
		else if (const UInt64 reserve = UInt64(2) << 30, freeBytes = FreeMemory(); loadBytes > reserve / 4 && freeBytes < loadBytes * 2 + reserve)
			// loadBytes counts the whole scene read so far; loadName is only the object being read when RAM ran short.
			loadFailure = String("Not enough memory: the scene data read so far takes ") + String::IntToString(Int64(loadBytes >> 20)) +
				String(" MB (stopped at '") + loadName + String("'), and only ") + String::IntToString(Int64(freeBytes >> 20)) +
				String(" MB of RAM is free; about ") + String::IntToString(Int64((loadBytes * 2 + reserve) >> 20)) +
				String(" MB is needed. Close other programs, reduce the geometry, or set Cloner > Instance Mode to Multi-Instance or Render Instance.");
		if (loadFailure.IsPopulated())
			return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, loadFailure);
		return maxon::OK;
	}
	static maxon::Result<void> AppendWord(maxon::BaseArray<Update>& target,
		UInt32 kind, UInt64 id, UInt32 field, UInt32 value)
	{
		UChar bytes[4];
		Put32(bytes, value);
		return AppendField(target, { id, kind, field }, bytes, 4);
	}
	maxon::Result<void> Word(UInt32 kind, UInt64 id, UInt32 field, UInt32 value)
	{
		return AppendWord(updates, kind, id, field, value);
	}
	maxon::Result<void> MatrixField(UInt64 id, const Matrix& matrix)
	{
		UChar bytes[48];
		PutMatrix(bytes, matrix);
		return Add({ id, delta::Object, 1 }, bytes, 48);
	}
	maxon::Result<void> CommitMaterial(maxon::BaseArray<Update>& draft)
	{
		iferr_scope;
		// A draft replaces the material's whole graph. Drop unflushed graph/socket
		// fields of the same material (e.g. the neutral descriptor queued while an
		// image was pending): they describe another graph and the worker rejects the
		// transaction ("Stale or unknown material socket delta").
		maxon::BaseArray<UInt64> replaced;
		for (const auto& entry : draft)
			if (entry.key.kind == delta::Material && entry.key.field == delta::material::kGraphField) { replaced.Append(entry.key.id) iferr_return; }
		if (replaced.IsPopulated())
			for (Int i = updates.GetCount() - 1; i >= 0; --i)
			{
				const auto& key = updates[i].key;
				if (key.kind != delta::Material || (key.field != delta::material::kGraphField && !delta::material::IsSocketField(key.field)))
					continue;
				for (const UInt64 id : replaced) if (id == key.id) { updates.Erase(i) iferr_return; break; }
			}
		// Resize allocates before any move. Failure leaves the published draft out
		// of updates; subsequent moves of BaseArray payloads do not allocate.
		const Int first = updates.GetCount();
		updates.Resize(first + draft.GetCount()) iferr_return;
		for (Int i = 0; i < draft.GetCount(); ++i)
		{
			updates[first + i].key = draft[i].key;
			updates[first + i].data = std::move(draft[i].data);
		}
		return maxon::OK;
	}
	static maxon::Result<void> LegacyMaterialFields(maxon::BaseArray<Update>& draft,
		UInt64 id, const Material& material)
	{
		iferr_scope;
		UChar bytes[52], graph[80];
		WriteMaterial(bytes, material);
		const UInt32 graphSize = delta::material::LegacyGraph(delta::R32(bytes), graph);
		AppendWord(draft, delta::Material, id, 0, 1) iferr_return;
		AppendField(draft, { id, delta::Material, delta::material::kGraphField }, graph, graphSize) iferr_return;
		for (UInt32 i = 0; i < delta::R32(graph + 4); ++i)
		{
			const UChar *node = graph + delta::material::kHeader + i * delta::material::kNode;
			const UInt32 nodeId = delta::R32(node), type = delta::R32(node + 4);
			for (UInt32 socket = 1; socket <= delta::material::ParameterCount(type); ++socket)
			{
				UChar value[28];
				const UInt32 size = delta::material::LegacyParameter(bytes, nodeId, socket, value, delta::R64(graph + 16));
				AppendField(draft, { id, delta::Material, delta::material::Field(nodeId, socket) }, value, size) iferr_return;
			}
		}
		return maxon::OK;
	}
	maxon::Result<void> BuildMaterialFields(BaseMaterial *source, UInt64 id,
		maxon::BaseArray<Update>& draft, String& reason, Bool& rejected, Bool& pending)
	{
		Exporter controls;
		MaterialGraphData authored;
		iferr_scope_handler
		{
			// MaterialSlot can fail before its caller gets a slot. Preserve its
			// detailed reason here, rather than checking controls.error afterwards.
			if (controls.error.IsPopulated()) reason = controls.error;
			if (reason.IsEmpty()) reason = String(err.ToString());
			rejected = authored.inputRejected || controls.error.IsPopulated();
			return err;
		};
		if (!::cinecycles::CaptureContext())
			return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Material graph capture requires a non-draw main-thread context."_s);
		controls.document = document;
		controls.ocio = ocio;
		controls.renderInit.Init(document);
		controls.stableSlots = true;
		captureTimeDependent = false;
		Bool ownGraph = ReadCinecyclesGraph(source, document, authored, reason, &imagePaths) iferr_return;
		captureTimeDependent = authored.timeDependent;
        const Bool cinecyclesGraph=ownGraph;
		if(!ownGraph) { ownGraph=ReadForeignMaterialGraph(source,document,authored,reason,&imagePaths,id,mailbox?mailbox->Epoch():(offline?1:0),referenceOnly) iferr_return; }
		if (authored.pendingImages) { pending = true; return maxon::OK; }
        if(cinecyclesGraph && !referenceOnly)
        {
            FeedbackContext context;context.document=document->GetDocumentName().GetString();
            context.epoch=mailbox?mailbox->Epoch():(offline?1:0);context.entity=id;
            // Own graphs have no foreign reader snapshot. Resolve missing-image
            // warnings only after a complete capture, never while it is loading.
            FeedbackBeginSnapshot(context);
            for(const auto& issue:authored.imageIssues)
            {
                context.path=(source?source->GetName():String("default"))+String(" / ")+issue.path+String(" / ")+issue.source;
                Feedback(FeedbackLevel::Warning,"material.image_unavailable"_s,
                    String("Image unavailable; consumer input constant retained; remaining material/scene stay active. URL=")+
                    issue.source+String(" | ")+issue.detail,context);
            }
            FeedbackEndSnapshot(context);
        }
		if (!ownGraph)
		{
			const UInt32 slot = controls.MaterialSlot(source) iferr_return;
			return LegacyMaterialFields(draft, id, controls.materials[slot]);
		}
		namespace m = delta::material;
		const auto *graph = authored.structure.GetFirst();
		// An invalid serializer result is a protocol/programming error, never a
		// user-material fallback. Check before accessing the graph header.
		if (!m::ValidGraph(graph, unsigned(authored.structure.GetCount())))
			return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Invalid generated material graph description."_s);
		const UInt64 generation = delta::R64(graph + 16);
		AppendWord(draft, delta::Material, id, 0, 1) iferr_return;
		AppendField(draft, { id, delta::Material, m::kGraphField }, graph, authored.structure.GetCount()) iferr_return;
		// Every B/C branch is converted once, including mixed shader graphs.
		for (const auto& surface : authored.surfaces)
		{
			// Uniform inputs use the existing document->linear RGB conversion.
			// Emission stays split into Color and Strength when either is linked.
			auto v = surface.values;
			v.color = controls.Linear(v.color);
			v.emission = controls.Linear(v.emission);
			auto finite = [](const Vector& c) -> Bool
			{ return c.x >= -1.0e9 && c.x <= 1.0e9 && c.y >= -1.0e9 && c.y <= 1.0e9 && c.z >= -1.0e9 && c.z <= 1.0e9; };
			if (!finite(v.color) || !finite(v.emission))
			{
				rejected = true;
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Non-finite material color/emission."_s);
			}
            // Preserve finite scene-linear RGB on both capture paths.
            // Pinned Cycles owns the closure's physical-domain clamps.
			UChar legacy[52];
			WriteMaterial(legacy, v);
			for (UInt32 socket = 1; socket <= 9; ++socket)
			{
				UChar value[28];
				const UInt32 size = m::LegacyParameter(legacy, surface.id, socket, value, generation);
				if (socket == 9) delta::WF(value + m::kValueHeader, Float32(v.emissionStrength));
				if (!m::ValidParameter(m::Principled, socket, value, size, generation))
				{
					rejected = true;
					reason = String("Invalid Cyclex material socket ") + String::IntToString(Int32(socket));
					return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid Cyclex material socket range."_s);
				}
				AppendField(draft, { id, delta::Material, m::Field(surface.id, socket) }, value, size) iferr_return;
			}
		}
		for (const auto& image : authored.images)
		{
			const Int32 length = image.filename.GetCStringLen(STRINGENCODING::UTF8);
			if (length < 0 || length >= 32768)
			{
				rejected = true;
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Image path too long."_s);
			}
			Bytes path;
			path.Resize(m::kValueHeader + length + 1) iferr_return;
			delta::W64(path.GetFirst(), generation); delta::W32(path.GetFirst() + 8, m::Utf8); delta::W32(path.GetFirst() + 12, 0);
			image.filename.GetCString(reinterpret_cast<Char *>(path.GetFirst() + m::kValueHeader), length + 1, STRINGENCODING::UTF8);
			AppendField(draft, { id, delta::Material, m::Field(image.id, 1) }, path.GetFirst(), path.GetCount()) iferr_return;
			const UInt32 options[] = { image.colorspace, image.interpolation, image.extension, image.alpha };
			for (UInt32 option = 0; option < 4; ++option)
			{
				UChar value[20];
				delta::W64(value, generation); delta::W32(value + 8, m::Word); delta::W32(value + 12, 0);
				delta::W32(value + m::kValueHeader, options[option]);
				AppendField(draft, { id, delta::Material, m::Field(image.id, option + 2) }, value, sizeof(value)) iferr_return;
			}
		}
		for (const auto& parameter : authored.parameters)
		{
			Bytes value;
			value.Resize(m::kValueHeader + parameter.bytes.GetCount()) iferr_return;
			delta::W64(value.GetFirst(), generation); delta::W32(value.GetFirst() + 8, parameter.type); delta::W32(value.GetFirst() + 12, 0);
			CopyMem(parameter.bytes.GetFirst(), value.GetFirst() + m::kValueHeader, parameter.bytes.GetCount());
			const UInt32 type = m::TypeOf(graph, parameter.node);
			// Color widgets on explicit color layers/transparent shaders follow the
			// same document->linear path as Surface colors, once. Linked image RGB
			// and numeric masks keep their own native color/data semantics.
			// Size is checked before the in-place pass: ValidParameter runs only afterwards,
			// so a short table must never be walked as kRampSamples RGBA entries.
			if(type==m::ColorRamp && parameter.type==m::FloatTable &&
			   parameter.bytes.GetCount()>=Int(m::kRampSamples)*16) {
                auto *table=value.GetFirst()+m::kValueHeader;
                for(UInt32 sample=0;sample<m::kRampSamples;++sample) {
                    auto *rgba=table+sample*16;
                    const Vector color=controls.Linear(Vector(delta::RF(rgba),delta::RF(rgba+4),delta::RF(rgba+8)));
                    delta::WF(rgba,Float32(color.x));delta::WF(rgba+4,Float32(color.y));delta::WF(rgba+8,Float32(color.z));
                } // Alpha is data, not transformed.
            }
            if (parameter.type == m::Color3 && (type == m::MixColor || type == m::Transparent || m::NewColorParameter(type,parameter.socket) || (m::IsPrincipled(type) && (parameter.socket==1 || parameter.socket==2 || parameter.socket==12 || parameter.socket==16))))
			{
				auto *p = value.GetFirst() + m::kValueHeader;
                const Vector captured(delta::RF(p), delta::RF(p + 4), delta::RF(p + 8));
				const auto color = controls.Linear(captured);
                if (!referenceOnly && (color.x<0 || color.y<0 || color.z<0 || color.x>1 || color.y>1 || color.z>1))
                {
                    FeedbackContext context;context.document=document->GetDocumentName().GetString();
                    context.epoch=mailbox?mailbox->Epoch():(offline?1:0);context.entity=id;context.parameter=Int32(parameter.socket);
                    context.path=(source?source->GetName():String("default"))+String(" / ")+String(m::ParameterName(type,parameter.socket));
                    Feedback(FeedbackLevel::Info,"color.linear_rgb"_s,
                        String("Scene-linear RGB retained for Cycles closure: authored=[")+
                        String::FloatToString(captured.x)+String(",")+String::FloatToString(captured.y)+String(",")+String::FloatToString(captured.z)+
                        String("] translated=[")+String::FloatToString(color.x)+String(",")+String::FloatToString(color.y)+String(",")+String::FloatToString(color.z)+
                        String("] stage=document-to-linear; no authoring clamp."),context);
                }
				delta::WF(p, Float32(color.x)); delta::WF(p + 4, Float32(color.y)); delta::WF(p + 8, Float32(color.z));
			}
			if (!m::ValidParameter(type, parameter.socket, value.GetFirst(), UInt32(value.GetCount()), generation))
			{
				rejected = true;
				const char *name = m::ParameterName(type, parameter.socket);
				reason = String("Invalid material node ") + String::IntToString(Int32(parameter.node)) +
					String(" type=") + String::IntToString(Int32(type)) + String(" parameter ") +
                    String(name ? name : "unknown") + String(" [") + String::IntToString(Int32(parameter.socket)) + String("]");
                reason+=String(" | source material='")+(source?source->GetName():String("default"))+String("' value_type=")+
                    String::IntToString(Int32(parameter.type))+String(" byte_count=")+String::IntToString(Int32(parameter.bytes.GetCount()))+String(" authored=[");
                for(Int component=0;component<12 && component+4<=parameter.bytes.GetCount();component+=4)
                    reason+=(component?String(","):String())+String::FloatToString(delta::RF(parameter.bytes.GetFirst()+component));
                reason+=String("] translated=[");
                for(Int component=m::kValueHeader;component<m::kValueHeader+12 && component+4<=value.GetCount();component+=4)
                    reason+=(component>m::kValueHeader?String(","):String())+String::FloatToString(delta::RF(value.GetFirst()+component));
                reason+=String("] stage=material parameter validation");
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
					"Invalid material node parameter (zero scale, non-finite or outside its supported range)."_s);
			}
			AppendField(draft, { id, delta::Material, m::Field(parameter.node, parameter.socket) }, value.GetFirst(), value.GetCount()) iferr_return;
		}
		return maxon::OK;
	}
	void MaterialDiagnostic(const String& message)
	{
		if (referenceOnly || materialDiagnostics.GetLength() >= 16000) return;
		const Int available = 16000 - materialDiagnostics.GetLength();
		materialDiagnostics += message.GetLength() <= available ? message :
			message.SubStr(0, available) + String("\n[material diagnostics truncated]");
		materialDiagnostics += String("\n");
	}
	maxon::Result<void> MaterialFields(BaseMaterial *source, UInt64 id,
		MaterialSource *item = nullptr, Bool evaluateInClay = false)
	{
        if(!referenceOnly && source && ::cinecycles::CaptureContext())
            FeedbackEntity(mailbox?mailbox->Epoch():(offline?1:0),id,source->GetName());
		String reason;
		iferr_scope_handler
		{
			String cause = String(err.ToString());
			if (reason.IsPopulated()) cause += String("\nMaterial detail: ") + reason;
			CaptureFailure("material translation"_s, cause, nullptr, id, source);
			return err;
		};
		if (source && clay && !evaluateInClay)
		{
			// Retain an existing descriptor; new IDs need only a valid neutral
			// descriptor while the worker's ready Clay override is active.
			if (!item || !item->initialized)
			{
				maxon::BaseArray<Update> draft;
				LegacyMaterialFields(draft, id, Material{}) iferr_return;
				CommitMaterial(draft) iferr_return;
			}
			if (item && !item->deferred) { item->deferred = true; ++stats.deferredMaterials; }
			return maxon::OK;
		}
		// Count actual translations, including initial/final/resource-only paths.
		// Record the revision BEFORE capture: a completion racing this attempt
		// must remain visible to the next main-thread observation.
		++stats.materialCaptures;
		if (item)
		{
			item->lastCheck = GetTickCount64();
			item->imageRevision = materialImageRevision;
		}
		maxon::BaseArray<Update> draft;
		Bool placeholder = false, rejected = false, pending = false;
		captureTimeDependent = false;
		finally { if (item) { item->timeDependent = captureTimeDependent; item->frame = DocumentFrame(); } };
		iferr (BuildMaterialFields(source, id, draft, reason, rejected, pending))
		{
			if (reason.IsEmpty()) reason = String(err.ToString());
			// Only user graph/value rejection is recoverable at this boundary.
			// NullptrError derives from IllegalArgumentError in SDK2026.3, hence
			// the explicit exclusion. OOM, cancellation, state/API and protocol
			// errors propagate; aggregated errors are not flattened into fallback.
			if (!source || !rejected || !err.IsInstanceOf<maxon::IllegalArgumentError>() ||
				err.IsInstanceOf<maxon::NullptrError>()) { iferr_throw(err); }
			draft.Reset();
			Material fallback;
			fallback.color = Vector(1, 0, 1);
			LegacyMaterialFields(draft, id, fallback) iferr_return;
			placeholder = true;
		}
		if (pending)
		{
			// Keep the last complete shader while the SDK resolves the new file.
			// A new ID gets a complete neutral descriptor, never a partial graph.
			if (!item || !item->initialized)
			{
				draft.Reset();
				LegacyMaterialFields(draft, id, Material{}) iferr_return;
				CommitMaterial(draft) iferr_return;
			}
			if (item && !item->imagePending)
			{
				item->imagePending = true; ++stats.pendingImages;
				if (!item->placeholder)
					MaterialDiagnostic(String("Cyclex: resolving image resource for '") + source->GetName() + String("' in background."));
			}
			return maxon::OK;
		}
		CommitMaterial(draft) iferr_return;
		if (item)
		{
			if (placeholder && (!item->placeholder || item->warning != reason))
				MaterialDiagnostic(String("Cyclex [X]: material '") + source->GetName() +
					String("' id=") + String::IntToString(Int64(id)) + String(" uses a magenta placeholder: ") + reason);
			else if (!placeholder && item->placeholder)
				MaterialDiagnostic(String("Cyclex: material '") + source->GetName() +
					String("' id=") + String::IntToString(Int64(id)) + String(" restored by material delta."));
			if (placeholder != item->placeholder)
			{
				if (placeholder) ++stats.placeholderMaterials;
				else --stats.placeholderMaterials;
			}
			if (item->deferred) { item->deferred = false; --stats.deferredMaterials; }
			if (item->imagePending)
			{
				item->imagePending = false; --stats.pendingImages;
				if (!placeholder) MaterialDiagnostic(String("Cyclex: image resource resolution completed for '") + source->GetName() + String("'."));
			}
			item->placeholder = placeholder;
			item->warning = placeholder ? reason : String();
		}
		return maxon::OK;
	}
	void ObserveMaterialImages()
	{
		// Only acquire the existing owned completion flags. No graph walk, file IO
		// or job Wait here; one scan serves every material in this polling slice.
		for (auto& path : imagePaths)
		{
			if (!path.asset || path.completionObserved ||
				!path.asset->ready.load(std::memory_order_acquire)) continue;
			path.completionObserved = true;
			if (++materialImageRevision == 0)
			{
				materialImageRevision = 1;
				for (auto& item : materials) item.imageRevision = 0;
			}
		}
	}
	Bool MaterialRetryDue(const MaterialSource& item, UInt64 now, Bool prioritized = false) const
	{
		// Retain the conservative recovery sweep, including global IO queue
		// capacity freed by jobs belonging to another scene and asset retries.
		// A poll's now may precede a material created later in its Structure step.
		// Outstanding work (image IO, placeholder, Clay-deferred) retries every 2s.
		// Healthy materials are covered by DATA dirty + graph modification stamps;
		// their full re-translation was the dominant main-thread cost (every visit
		// once a scene has more than ~25 materials), so their sweep is slow.
		const UInt64 interval = (prioritized || item.imagePending || item.placeholder || item.deferred) ? 2000 : 30000; // selected = being authored
		return (now >= item.lastCheck && now - item.lastCheck >= interval) ||
			(item.imagePending && item.imageRevision != materialImageRevision);
	}
	maxon::Result<void> CheckMaterial(BaseMaterial *source, MaterialSource& item, UInt64 now, Bool force = false, Bool prioritized = false)
	{
		iferr_scope;
		// Selected materials are also present in the background registry. Visit
		// once per pass, even when a selected material is still waiting on IO.
		if (pollingMaterials && item.checkedPass == materialPass) return maxon::OK;
		UInt64 stamp = 0;
		// No graph access from Draw or while Clay bypasses user shading.
		Bool hasGraph = item.hasGraph;
		if (!clay) { hasGraph = ReadCinecyclesGraphStamp(source, stamp) iferr_return; }
		const UInt32 dirty = source->GetDirty(DIRTYFLAGS::DATA);
		const Bool wasInactive = !item.active;
		const Bool changed = force || wasInactive || !item.initialized || dirty != item.dirty || hasGraph != item.hasGraph ||
			stamp != item.graphStamp || (item.timeDependent && item.frame != DocumentFrame());
		// At most one pure recovery-sweep translation per pass (image completions are
		// not capped); a skipped one stays due and is retried on the next pass.
		Bool sweep = !changed && MaterialRetryDue(item, now, prioritized);
		if (sweep && pollingMaterials && !item.imagePending && !prioritized && sweepTranslations >= 1) sweep = false;
		if (changed || sweep)
		{
			if (sweep && pollingMaterials) ++sweepTranslations;
			if (wasInactive) item.initialized = false; // Undo/reinsert must publish a complete descriptor.
			MaterialFields(source, item.id, &item) iferr_return;
			item.lastCheck = now; item.dirty = dirty; item.graphStamp = stamp;
			item.hasGraph = hasGraph; item.initialized = true; item.active = true;
		}
		if (pollingMaterials) item.checkedPass = materialPass;
		return maxon::OK;
	}
	maxon::Result<void> PollMaterials(UInt64 now, Bool full)
	{
		iferr_scope;
		if (++materialPass == 0)
		{
			materialPass = 1;
			for (auto& item : materials) item.checkedPass = 0;
		}
		pollingMaterials = true;sweepTranslations = 0;
		finally { pollingMaterials = false; };
		ObserveMaterialImages();
		// Prioritize the material being authored, even when its native DATA stamp
		// did not change. All other graphs are checked in a bounded background slice.
		AutoAlloc<AtomArray> selected;
		if (!selected) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
		document->GetActiveMaterials(*selected);
		const UInt64 start = GetTickCount64();
		for (Int32 i = 0; i < selected->GetCount() && (full || GetTickCount64() - start < 2); ++i)
		{
			auto *material = static_cast<BaseMaterial *>(selected->GetIndex(i));
			if (material->GetType() == Mhair) continue; // Read with its strands.
			const UInt64 id = MaterialId(material) iferr_return;
			(void)id;
			if (Int *index = materialLookup.FindValue(material)) { CheckMaterial(material, materials[*index], now, full, true) iferr_return; }
		}
		// Image sequences follow the timeline outside the bounded rotating slice.
		const Int frame = DocumentFrame();
		for (auto& item : materials)
		{
			if (!item.active || !item.timeDependent || item.frame == frame || item.checkedPass == materialPass) continue;
			if (auto *material = static_cast<BaseMaterial *>(item.link->GetLink(document)))
				{ CheckMaterial(material, item, now, false, true) iferr_return; }
		}
		Int visited = 0, backgroundChecked = 0;
		// A slow selected capture must not starve the rotating registry forever.
		// The 2ms target is cooperative: allow one unvisited background entry,
		// passing already-selected duplicates without counting them as work.
		while (visited < materials.GetCount() && (full || backgroundChecked == 0 || GetTickCount64() - start < 2))
		{
			if (materialCursor >= materials.GetCount()) materialCursor = 0;
			auto& item = materials[materialCursor++]; ++visited;
			if (item.checkedPass == materialPass) continue;
			++backgroundChecked;
			auto *material = static_cast<BaseMaterial *>(item.link->GetLink(document));
			if (material) { CheckMaterial(material, item, now, full) iferr_return; continue; }
			// Delete only after assignment reconciliation has removed all references.
			Bool referenced = false;
			for (const auto& root : roots) if (root.active)
				for (const auto& surface : root.surfaces)
					for (UInt64 id : surface.bindings) referenced = referenced || id == item.id;
            for(const auto& root:roots)if(root.active&&root.curveOn&&root.curveMaterial==item.id)referenced=true;
            for(const auto& root:roots)if(root.active&&root.volumeOn&&root.volumeMaterial==item.id)referenced=true;
			if (!referenced && item.active)
			{
				Word(delta::Material, item.id, 0, 0) iferr_return; item.active = false;
				if (item.placeholder) { item.placeholder = false; --stats.placeholderMaterials; }
				if (item.deferred) { item.deferred = false; --stats.deferredMaterials; }
				if (item.imagePending) { item.imagePending = false; --stats.pendingImages; }
			}
		}
		return maxon::OK;
	}
	Bool PollImageResources()
	{
		iferr_scope_handler
		{
			CaptureFailure("pending image resource"_s, String(err.ToString()));
			return false;
		};
		if (!Flush()) return false;
		if (!updates.IsEmpty() || !stats.pendingImages) return true;
		ObserveMaterialImages();
        const UInt64 lightStart=GetTickCount64();
        for(auto& root:roots)
        {
            if(GetTickCount64()-lightStart>=2)break;
            Bool pending=root.lightState.pending;
            for(const auto& generated:root.generatedLights)pending=pending||generated.lightState.pending;
            if(root.active && pending)CheckRoot(root) iferr_return;
        }
		const UInt64 started = GetTickCount64();
		Int visited = 0;
		while (visited < materials.GetCount() && GetTickCount64() - started < 2)
		{
			if (materialCursor >= materials.GetCount()) materialCursor = 0;
			auto& item = materials[materialCursor++];
			++visited;
			if (!item.active || !item.imagePending) continue;
			auto *material = static_cast<BaseMaterial *>(item.link->GetLink(document));
			if (!material) { item.imagePending = false; --stats.pendingImages; continue; }
			if (!MaterialRetryDue(item, GetTickCount64())) continue;
			MaterialFields(material, item.id, &item) iferr_return;
			item.lastCheck = GetTickCount64();
		}
		CameraFields() iferr_return;
		return Flush();
	}
	Bool SetClay(Bool value)
	{
		iferr_scope_handler
		{
			CaptureFailure("Clay material refresh"_s, String(err.ToString()));
			return false;
		};
		if (value == clay) return true;
		if (!value)
			{ for (auto& item : materials)
				{ if (item.active)
					{ if (auto *source = static_cast<BaseMaterial *>(item.link->GetLink(document)))
					{
						MaterialFields(source, item.id, &item, true) iferr_return;
						item.initialized = true;
						item.dirty = source->GetDirty(DIRTYFLAGS::DATA);
						item.lastCheck = GetTickCount64();
					} } } }
		// Publish the completed descriptors and flag in one mailbox batch. If
		// busy, Flush retains this entire batch; no shader-less Clay OFF frame.
		Word(delta::Settings, 1, 1, value ? 1 : 0) iferr_return;
		clay = value;
		return Flush();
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
			{
				if (!item.active) { CheckMaterial(source, item, GetTickCount64(), true) iferr_return; }
				return item.id;
			}
		}
		MaterialSource item;
		item.link = BaseLink::Alloc();
		if (!item.link)
			return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
		item.link->SetLink(source);
		item.id = nextId++;
		const Int index = materials.GetCount();
		iferr (materials.Append(item)) { BaseLink::Free(item.link); return err; }
		materialLookup.Insert(source, index) iferr_return;
		// Capture the initial graph stamp with the descriptor, rather than
		// immediately translating the new material again on the next poll.
		CheckMaterial(source, materials[index], GetTickCount64()) iferr_return;
		return item.id;
	}
	Bool Flush()
	{
		iferr_scope_handler
		{
			return false;
		};
		if (referenceOnly || offline || updates.IsEmpty())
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
	// Fast local hash (never sent): eight bytes per step. The wire topology hash stays delta::Hash.
	static UInt64 FoldHash(const void *data, Int size, UInt64 h = 14695981039346656037ull)
	{
		const UChar *p = static_cast<const UChar *>(data);
		for (; size >= 8; size -= 8, p += 8)
		{
			UInt64 word;
			memcpy(&word, p, 8);
			h = (h ^ word) * 0x9E3779B97F4A7C15ull;
			h ^= h >> 32;
		}
		for (; size > 0; --size, ++p)
			h = (h ^ UInt64(*p)) * 1099511628211ull;
		return h;
	}
	static UInt64 FoldSelection(const BaseSelect *selection, UInt64 h)
	{
		const Int32 segments = selection ? selection->GetSegments() : 0;
		for (Int32 i = 0; i < segments; ++i)
		{
			Int32 range[2] = { 0, 0 };
			selection->GetRange(i, LIMIT<Int32>::MAX, &range[0], &range[1]);
			h = FoldHash(range, sizeof(range), h);
		}
		return FoldHash(&segments, sizeof(segments), h);
	}
	static Bool ContentTag(const BaseTag *tag)
	{
		return tag->IsInstanceOf(Ttexture) || tag->IsInstanceOf(Tuvw) || tag->IsInstanceOf(Tphong) || tag->IsInstanceOf(Tnormal) ||
			tag->IsInstanceOf(Tvertexmap) || tag->IsInstanceOf(Tvertexcolor) || tag->IsInstanceOf(Tpolygonselection) ||
			tag->IsInstanceOf(Tcompositing) || tag->GetType() == kCinecyclesObjectTagId;
	}
	static UInt64 FoldContainer(const BaseContainer& data, UInt64 h)
	{
		BrowseContainer browse(const_cast<BaseContainer *>(&data)); // Read only; the SDK takes a non-const pointer.
		Int32 id = 0;
		GeData *value = nullptr;
		while (browse.GetNext(&id, &value))
		{
			const Int32 type = value->GetType();
			h = FoldHash(&id, sizeof(id), FoldHash(&type, sizeof(type), h));
			if (type == DA_LONG) { const Int32 v = value->GetInt32(); h = FoldHash(&v, sizeof(v), h); }
			else if (type == DA_LLONG) { const Int64 v = value->GetInt64(); h = FoldHash(&v, sizeof(v), h); }
			else if (type == DA_REAL) { const Float v = value->GetFloat(); h = FoldHash(&v, sizeof(v), h); }
			else if (type == DA_VECTOR) { const Vector v = value->GetVector(); h = FoldHash(&v, sizeof(v), h); }
			else if (type == DA_STRING) { const UInt64 v = UInt64(value->GetString().GetHashCode()); h = FoldHash(&v, sizeof(v), h); }
		}
		return h;
	}
	// Cheap stamp of the same tags, to keep a computed content key.
	static UInt64 ChainStamp(PolygonObject *mesh)
	{
		UInt64 h = 14695981039346656037ull;
		for (BaseObject *parent = mesh; parent; parent = AssignmentParent(parent))
			for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
				if (ContentTag(tag))
				{
					const UInt64 fields[3] = { reinterpret_cast<UInt64>(tag), UInt64(tag->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::SELECT)),
						UInt64(tag->GetName().GetHashCode()) };
					h = FoldHash(fields, sizeof(fields), h);
				}
		return h;
	}
	// Everything that decides the published Mesh fields, by value. Clones of a Cloner in Instance mode are
	// separate polygon objects with copied tags: equal keys mean that one uploaded mesh serves them all.
	static UInt64 MeshContentKey(PolygonObject *mesh, BaseMaterial *inherited)
	{
		const Int points = mesh->GetPointCount(), faces = mesh->GetPolygonCount();
		const Vector *pointData = mesh->GetPointR();
		const CPolygon *polygonData = mesh->GetPolygonR();
		if (!points || !faces || !pointData || !polygonData) return 0;
		const UInt64 head[3] = { UInt64(points), UInt64(faces), reinterpret_cast<UInt64>(inherited) };
		UInt64 h = FoldHash(head, sizeof(head));
		h = FoldHash(pointData, points * Int(sizeof(Vector)), h);
		h = FoldHash(polygonData, faces * Int(sizeof(CPolygon)), h);
		h = FoldSelection(mesh->GetPhongBreak(), h);
		for (BaseObject *parent = mesh; parent; parent = AssignmentParent(parent))
		{
			const UInt64 step = 0x7061726E74ull;
			h = FoldHash(&step, sizeof(step), h);
			for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
			{
				if (!ContentTag(tag)) continue;
				const UInt64 fields[2] = { UInt64(tag->GetType()), UInt64(tag->GetName().GetHashCode()) };
				h = FoldHash(fields, sizeof(fields), h);
				h = FoldContainer(tag->GetDataInstanceRef(), h);
				if (tag->IsInstanceOf(Ttexture))
				{
					auto *texture = static_cast<TextureTag *>(tag);
					const UInt64 material = reinterpret_cast<UInt64>(texture->GetMaterial());
					const Matrix local = texture->GetMl();
					h = FoldHash(&material, sizeof(material), FoldHash(&local, sizeof(local), h));
				}
				else if (tag->IsInstanceOf(Tpolygonselection))
					h = FoldSelection(static_cast<SelectionTag *>(tag)->GetBaseSelect(), h);
				else if (tag->IsInstanceOf(Tuvw) || tag->IsInstanceOf(Tnormal) || tag->IsInstanceOf(Tvertexmap) || tag->IsInstanceOf(Tvertexcolor))
				{
					auto *variable = static_cast<VariableTag *>(tag);
					const void *raw = variable->GetLowlevelDataAddressR();
					const Int size = Int(variable->GetDataCount()) * Int(variable->GetDataSize());
					if (size && !raw) return 0;
					h = FoldHash(raw, size, FoldHash(&size, sizeof(size), h));
					if (tag->IsInstanceOf(Tvertexcolor))
					{
						const UInt64 domain = static_cast<VertexColorTag *>(tag)->IsPerPointColor() ? 1 : 2;
						h = FoldHash(&domain, sizeof(domain), h);
					}
				}
			}
		}
		return h ? h : 1;
	}
	// Content hash of everything Geometry()/Exporter.Do reads from a polygon object:
	// points, polygons, every tag in the assignment chain (including UV/texture/selection
	// tags, because material slots per face depend on them) and the inherited material.
	// Conservative by design: any tag edit changes it. Returns 0 when it cannot be computed.
	static UInt64 MeshInputHash(PolygonObject *mesh, BaseMaterial *inherited)
	{
		const Int points = mesh->GetPointCount(), faces = mesh->GetPolygonCount();
		const Vector *pointData = mesh->GetPointR();
		const CPolygon *polygonData = mesh->GetPolygonR();
		const UInt64 pointBytes = UInt64(points) * sizeof(Vector), polygonBytes = UInt64(faces) * sizeof(CPolygon);
		if ((points && !pointData) || (faces && !polygonData) || pointBytes > 0xFFFFFFFFull || polygonBytes > 0xFFFFFFFFull)
			return 0;
		UInt64 h = 14695981039346656037ull;
		h = delta::Hash(reinterpret_cast<const unsigned char *>(&points), sizeof(points), h);
		h = delta::Hash(reinterpret_cast<const unsigned char *>(&faces), sizeof(faces), h);
		if (points) h = FoldHash(pointData, Int(pointBytes), h);
		if (faces) h = FoldHash(polygonData, Int(polygonBytes), h);
		const UInt64 material = reinterpret_cast<UInt64>(inherited);
		h = delta::Hash(reinterpret_cast<const unsigned char *>(&material), sizeof(material), h);
		const BaseSelect *breaks = mesh->GetPhongBreak();
		if (breaks) { const UInt64 d = UInt64(breaks->GetDirty()); h = delta::Hash(reinterpret_cast<const unsigned char *>(&d), sizeof(d), h); }
		for (BaseObject *parent = mesh; parent; parent = AssignmentParent(parent))
			for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
			{
				const UInt64 fields[4] = { UInt64(tag->GetType()), reinterpret_cast<UInt64>(tag),
					UInt64(tag->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::SELECT)), UInt64(tag->GetName().GetHashCode()) };
				h = delta::Hash(reinterpret_cast<const unsigned char *>(fields), sizeof(fields), h);
				if (tag->IsInstanceOf(Tpolygonselection))
				{
					const BaseSelect *selection = static_cast<SelectionTag *>(tag)->GetBaseSelect();
					const UInt64 d = selection ? UInt64(selection->GetDirty()) : 0;
					h = delta::Hash(reinterpret_cast<const unsigned char *>(&d), sizeof(d), h);
				}
			}
		return h ? h : 1;
	}
	static UInt64 Tags(BaseObject *object)
	{
		UInt64 h = 14695981039346656037ull;
		// Phong edge-break edits can change the object's selection storage without
		// changing a Phong tag's DATA stamp. Include the SDK selection dirty counter.
		if (object->IsInstanceOf(Opolygon))
		{
			const BaseSelect *breaks = static_cast<PolygonObject *>(object)->GetPhongBreak();
			if (breaks) h = (h ^ UInt64(breaks->GetDirty())) * 1099511628211ull;
		}
		for (BaseObject *parent = object; parent; parent = AssignmentParent(parent))
			for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
			{
				if (tag->IsInstanceOf(Tuvw) || tag->IsInstanceOf(Ttexture) || tag->IsInstanceOf(Tpolygonselection) ||
						tag->GetType() == kCinecyclesObjectTagId || tag->IsInstanceOf(Tcompositing))
					continue; // UV/assignment/object properties have separate fields.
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
		iferr_scope_handler
		{
			CaptureFailure("UVW capture"_s, String(err.ToString()), mesh, surface.id);
			return err;
		};
		SceneReadBarrier() iferr_return;
		const UInt64 stamp = UvStamp(mesh);
		if (surface.uvInitialized && surface.uvStamp == stamp)
			return maxon::OK;
		Bytes bytes;
		surface.validUvs = 0;
		bytes.Resize(delta::kUvHeader) iferr_return;
		ClearMem(bytes.GetFirst(), bytes.GetCount());
		Put32(bytes.GetFirst(), delta::kUvVersion);
		Put32(bytes.GetFirst() + 4, UInt32(surface.triangleSources.GetCount()));
		delta::W64(bytes.GetFirst() + 8, surface.topology);
		UInt32 ordinal = 0, maps = 0;
		String audit;
		for (BaseTag *tag = mesh->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (!tag->IsInstanceOf(Tuvw))
				continue;
			const UInt32 current = ordinal++;
			if (current >= delta::kMaxUvMaps)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "More than 64 UVW tags on one mesh."_s);
			auto *uvTag = static_cast<UVWTag *>(tag);
			const auto handle = uvTag->GetDataAddressR();
			const Int32 dataCount = uvTag->GetDataCount();
			const String name = tag->GetName();
			auto note = [&](const char *status)
			{
				if (current >= 8) return; // Bound text; capture still handles every map.
				audit += String(" [") + String::IntToString(Int64(current)) + String(":'") +
					(name.GetLength() > 64 ? name.SubStr(0, 64) : name) + String("' uv_polygons=") +
					String::IntToString(dataCount) + String(" status=") + String(status) + String("]");
			};
			if (!handle || dataCount != mesh->GetPolygonCount())
			{
				note(!handle ? "no_data" : "polygon_domain_mismatch");
				GePrint(String("Cyclex: UVW polygon domain unavailable on '") + mesh->GetName() + String("'."));
				continue; // No guessed source/cache UVs and no fabricated zero coordinates.
			}
			const Int32 nameBytes = name.GetCStringLen(STRINGENCODING::UTF8);
			if (nameBytes < 0 || UInt32(nameBytes) > delta::kMaxUvName)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "UVW name exceeds UTF-8 limit."_s);
			maxon::BaseArray<Char> encoded;
			encoded.Resize(Int(nameBytes) + 1) iferr_return;
			name.GetCString(encoded.GetFirst(), encoded.GetCount(), STRINGENCODING::UTF8);
			const UInt64 coordinateBytes = UInt64(surface.triangleSources.GetCount()) * 24;
			const UInt64 size = UInt64(bytes.GetCount()) + 8 + UInt64(nameBytes) + coordinateBytes;
			if (size > scene_limits::kMaxSnapshotBytes)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "UVW data exceeds 1 GiB budget."_s);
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
				note("non_finite");
				bytes.Resize(start) iferr_return;
				GePrint(String("Cyclex: non-finite UVW map ignored on '") + mesh->GetName() + String("'."));
				continue;
			}
			note("captured");
			++maps;
			surface.validUvs |= UInt64(1) << current;
		}
		Put32(bytes.GetFirst() + 16, maps);
		if (!delta::ValidUv(bytes.GetFirst(), unsigned(bytes.GetCount())))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid captured UVW attributes."_s);
        // BindingFields appends private SDK-generated maps before publication.
        // The native map ordinals/names remain intact for explicit UV Map nodes.
        surface.nativeUvs.CopyFrom(bytes) iferr_return;
		surface.uvAudit = String("mesh_polygons=") + String::IntToString(mesh->GetPolygonCount()) +
			String(" uvw_tags=") + String::IntToString(Int64(ordinal)) + String(" captured_maps=") +
			String::IntToString(Int64(maps)) + String(" native_maps=") + audit + (ordinal > 8 ? String(" ...") : String());
		surface.uvStamp = stamp;
		surface.uvInitialized = true;
		return maxon::OK;
	}
	static UInt64 AttributeStamp(PolygonObject *mesh, UInt64 topology)
	{
		UInt64 stamp = 14695981039346656037ull ^ topology;
		for (BaseTag *tag = mesh->GetFirstTag(); tag; tag = tag->GetNext())
			if (tag->IsInstanceOf(Tvertexcolor) || tag->IsInstanceOf(Tvertexmap))
			{
				stamp = (stamp ^ reinterpret_cast<UInt64>(tag)) * 1099511628211ull;
				stamp = (stamp ^ UInt64(tag->GetName().GetHashCode())) * 1099511628211ull;
				stamp = (stamp ^ UInt64(tag->GetDirty(DIRTYFLAGS::DATA))) * 1099511628211ull;
				stamp = (stamp ^ UInt64(static_cast<VariableTag *>(tag)->GetDataCount())) * 1099511628211ull;
				if (tag->IsInstanceOf(Tvertexcolor))
					stamp = (stamp ^ UInt64(static_cast<VertexColorTag *>(tag)->IsPerPointColor() ? 1 : 2)) * 1099511628211ull;
			}
		return stamp;
	}
	// Mesh field 8: every named Vertex Color tag (RGBA) and Vertex Map tag (float) as
	// per-corner attributes on the exported triangles. Values are written as stored in
	// the tag (no colour conversion); Cycles reads them through Attribute / Color Attribute.
	maxon::Result<void> AttributeFields(Surface& surface, PolygonObject *mesh)
	{
		iferr_scope_handler
		{
			CaptureFailure("Vertex attribute capture"_s, String(err.ToString()), mesh, surface.id);
			return err;
		};
		SceneReadBarrier() iferr_return;
		const UInt64 stamp = AttributeStamp(mesh, surface.topology);
		if (surface.attributeInitialized && surface.attributeStamp == stamp)
			return maxon::OK;
		const Int triangles = surface.triangleSources.GetCount();
		const CPolygon *polygons = mesh->GetPolygonR();
		const Int32 pointCount = mesh->GetPointCount(), polygonCount = mesh->GetPolygonCount();
		Bytes bytes;
		bytes.Resize(delta::kAttributeHeader) iferr_return;
		ClearMem(bytes.GetFirst(), bytes.GetCount());
		Put32(bytes.GetFirst(), delta::kAttributeVersion);
		Put32(bytes.GetFirst() + 4, UInt32(triangles));
		delta::W64(bytes.GetFirst() + 8, surface.topology);
		UInt32 count = 0;
		maxon::BaseArray<String> names;
		for (BaseTag *tag = mesh->GetFirstTag(); tag && triangles && polygons; tag = tag->GetNext())
		{
			const Bool color = tag->IsInstanceOf(Tvertexcolor);
			if (!color && !tag->IsInstanceOf(Tvertexmap))
				continue;
			const String name = tag->GetName();
			auto skip = [&](const char *why)
			{
				GePrint(String("Cyclex: vertex attribute '") + name + String("' on '") + mesh->GetName() + String("' ignored: ") + String(why));
			};
			if (name.IsEmpty()) { skip("empty tag name"); continue; }
			Bool duplicate = false;
			for (const auto& previous : names) duplicate = duplicate || previous == name;
			if (duplicate) { skip("duplicate tag name"); continue; }
			if (count >= delta::kMaxAttributes) { skip("more than 64 attributes"); continue; }
			const Int32 dataCount = static_cast<VariableTag *>(tag)->GetDataCount();
			ConstVertexColorHandle colors = nullptr;
			const Float32 *weights = nullptr;
			Bool perPoint = true;
			if (color)
			{
				auto *vertexColor = static_cast<VertexColorTag *>(tag);
				colors = vertexColor->GetDataAddressR();
				perPoint = vertexColor->IsPerPointColor();
				if (!colors || dataCount != (perPoint ? pointCount : polygonCount)) { skip("data does not match the mesh"); continue; }
			}
			else
			{
				weights = static_cast<VertexMapTag *>(tag)->GetDataAddressR();
				if (!weights || dataCount != pointCount) { skip("data does not match the mesh points"); continue; }
			}
			const Int32 nameBytes = name.GetCStringLen(STRINGENCODING::UTF8);
			if (nameBytes <= 0 || UInt32(nameBytes) > delta::kMaxAttributeName) { skip("name exceeds the UTF-8 limit"); continue; }
			maxon::BaseArray<Char> encoded;
			encoded.Resize(Int(nameBytes) + 1) iferr_return;
			name.GetCString(encoded.GetFirst(), encoded.GetCount(), STRINGENCODING::UTF8);
			const UInt32 components = color ? 4 : 1;
			const UInt64 valueBytes = UInt64(triangles) * 3 * components * 4;
			const UInt64 size = UInt64(bytes.GetCount()) + 8 + UInt64(nameBytes) + valueBytes;
			if (size > scene_limits::kMaxSnapshotBytes)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Vertex attribute data exceeds 1 GiB budget."_s);
			const Int start = bytes.GetCount();
			bytes.Resize(Int(size)) iferr_return;
			UChar *record = bytes.GetFirst() + start;
			Put32(record, color ? delta::AttributeColor : delta::AttributeFloat);
			Put32(record + 4, UInt32(nameBytes));
			CopyMem(encoded.GetFirst(), record + 8, nameBytes);
			UChar *values = record + 8 + nameBytes;
			Bool valid = true;
			for (Int triangle = 0; triangle < triangles && valid; ++triangle)
			{
				const auto& source = surface.triangleSources[triangle];
				if (source.polygon >= UInt32(polygonCount))
					return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Vertex attribute source topology changed during capture."_s);
				const CPolygon& polygon = polygons[source.polygon];
				const Int32 points[4] = { polygon.a, polygon.b, polygon.c, polygon.d };
				VertexColorStruct corners;
				if (color && !perPoint) VertexColorTag::Get(colors, Int32(source.polygon), corners);
				for (Int32 corner = 0; corner < 3 && valid; ++corner)
				{
					const Int32 c = source.corners[corner], point = points[c];
					if (point < 0 || point >= pointCount)
						return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Vertex attribute point index out of range."_s);
					Float32 out[4] = { 0, 0, 0, 1 };
					if (color)
					{
						const maxon::ColorA32 value = perPoint ? VertexColorTag::Get(colors, nullptr, nullptr, point) :
							(c == 0 ? corners.a : (c == 1 ? corners.b : (c == 2 ? corners.c : corners.d)));
						out[0] = value.r; out[1] = value.g; out[2] = value.b; out[3] = value.a;
					}
					else out[0] = weights[point];
					for (UInt32 k = 0; k < components; ++k)
					{
						if (!delta::Finite(out[k])) { valid = false; break; }
						delta::WF(values + (triangle * 3 + corner) * components * 4 + k * 4, out[k]);
					}
				}
			}
			if (!valid)
			{
				bytes.Resize(start) iferr_return;
				skip("non-finite values");
				continue;
			}
			names.Append(name) iferr_return;
			++count;
		}
		surface.attributeStamp = stamp;
		surface.attributeInitialized = true;
		if ((!count && !surface.attributePublished) || !triangles)
			return maxon::OK; // nothing to publish or to retire
		Put32(bytes.GetFirst() + 16, count);
		if (!delta::ValidAttributes(bytes.GetFirst(), unsigned(bytes.GetCount())))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid captured vertex attributes."_s);
		Add({ surface.id, delta::Mesh, delta::kAttributeField }, bytes.GetFirst(), bytes.GetCount()) iferr_return;
		surface.attributePublished = surface.attributePublished || count != 0;
		return maxon::OK;
	}
	// G3b: Cyclex Object Tag Subdivision of the object itself or the generator whose cache it is.
	static const BaseTag *SubdivisionTag(BaseObject *object)
	{
		for (; object; object = object->GetCacheParent())
			if (const BaseTag *tag = object->GetTag(kCinecyclesObjectTagId))
				if (tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED, true)) return tag;
		return nullptr;
	}
	// Mesh field 7: the source polygon of every triangle, so the worker rebuilds Cycles
	// subdivision faces. Off publishes the tombstone once (fields cannot be deleted).
	maxon::Result<void> SubdivisionField(Surface& surface, PolygonObject *mesh)
	{
		iferr_scope;
		namespace s = delta::subdivision;
		const BaseTag *tag = SubdivisionTag(mesh);
		const BaseContainer empty;
		const BaseContainer& d = tag ? tag->GetDataInstanceRef() : empty;
		const UInt32 type = UInt32(ClampValue(d.GetInt32(CC_OBJECT_SUBD_TYPE, CC_OBJECT_SUBD_TYPE_NONE), Int32(0), Int32(2)));
		UChar header[s::kHeader]{};
		Put32(header, s::kVersion);
		if (type)
		{
			Put32(header + 4, UInt32(surface.triangleSources.GetCount()));
			Put32(header + 8, type);
			Put32(header + 12, d.GetInt32(CC_OBJECT_SUBD_SPACE, CC_OBJECT_SUBD_SPACE_PIXEL) == CC_OBJECT_SUBD_SPACE_OBJECT ? 1 : 0);
			Put32(header + 16, d.GetInt32(CC_OBJECT_SUBD_BOUNDARY, CC_OBJECT_SUBD_BOUNDARY_ALL) == CC_OBJECT_SUBD_BOUNDARY_KEEP_CORNERS ? 0 : 1);
			Put32(header + 20, UInt32(ClampValue(d.GetInt32(CC_OBJECT_SUBD_UV_SMOOTH, CC_OBJECT_SUBD_UV_BOUNDARIES), Int32(0), Int32(5))));
			PutFloat(header + 24, ClampValue(d.GetFloat(CC_OBJECT_SUBD_DICING_SCALE, 1), Float(0.01), Float(1000)));
			// Edge length authored in C4D centimetres; worker object space is metres.
			PutFloat(header + 28, ClampValue(d.GetFloat(CC_OBJECT_SUBD_OBJECT_RATE, 1) * kScale, Float(1.0e-6), Float(1.0e6)));
		}
		const UInt64 stamp = delta::Hash(header, s::kHeader, surface.topology ^ UInt64(surface.triangleSources.GetCount()));
		if (surface.subdivisionInitialized && surface.subdivisionStamp == stamp) return maxon::OK;
		if (!type && !surface.subdivisionPublished)
		{
			surface.subdivisionStamp = stamp; surface.subdivisionInitialized = true;
			return maxon::OK; // never published: nothing to retire
		}
		Bytes bytes;
		const Int count = type ? surface.triangleSources.GetCount() : 0;
		bytes.Resize(s::kHeader + count * s::kRecord) iferr_return;
		CopyMem(header, bytes.GetFirst(), s::kHeader);
		for (Int t = 0; t < count; ++t)
		{
			UChar *record = bytes.GetFirst() + s::kHeader + t * s::kRecord;
			const auto& source = surface.triangleSources[t];
			Put32(record, source.polygon);
			record[4] = source.corners[0]; record[5] = source.corners[1]; record[6] = source.corners[2]; record[7] = 0;
		}
		if (!s::Valid(bytes.GetFirst(), unsigned(bytes.GetCount())))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid captured subdivision map."_s);
		Add({ surface.id, delta::Mesh, s::kField }, bytes.GetFirst(), bytes.GetCount()) iferr_return;
		surface.subdivisionStamp = stamp;
		surface.subdivisionInitialized = true;
		surface.subdivisionPublished = type != 0;
		return maxon::OK;
	}
	static UInt64 AssignmentStamp(PolygonObject *mesh)
	{
		UInt64 h = 14695981039346656037ull;
		for (BaseObject *owner = mesh; owner; owner = AssignmentParent(owner))
			for (BaseTag *tag = owner->GetFirstTag(); tag; tag = tag->GetNext())
			{
				if (!tag->IsInstanceOf(Ttexture) && !tag->IsInstanceOf(Tpolygonselection) && !tag->IsInstanceOf(Tuvw)) continue;
				h = (h ^ reinterpret_cast<UInt64>(tag)) * 1099511628211ull;
				if (tag->IsInstanceOf(Ttexture))
				{
					h = (h ^ reinterpret_cast<UInt64>(static_cast<TextureTag *>(tag)->GetMaterial())) * 1099511628211ull;
					h = (h ^ UInt64(lux::Text(*tag, TEXTURETAG_RESTRICTION).GetHashCode())) * 1099511628211ull;
					h = (h ^ UInt64(PartialTextureTag(tag) ? 1 : 0)) * 1099511628211ull; // M15: stacks follow Tile/Side
				}
				if (tag->IsInstanceOf(Tpolygonselection))
				{
					h = (h ^ UInt64(tag->GetName().GetHashCode())) * 1099511628211ull;
					const auto *select = static_cast<SelectionTag *>(tag)->GetBaseSelect();
					if (select) h = (h ^ UInt64(select->GetDirty())) * 1099511628211ull;
				}
			}
		return h; // Axis/offset edits intentionally do not trigger a face-resolution pass.
	}
	maxon::Result<Int> BindingId(Surface& surface, PolygonObject *mesh, const FaceAssignment& value)
	{
		iferr_scope;
		Bool native = false;
		if (value.owner)
			if (Int *index = rootLookup.FindValue(value.owner)) native = roots[*index].link->GetLink(document) == value.owner;
		Int32 ordinal = 0, depth = 0;
		if (value.tag)
			for (BaseTag *tag = value.owner->GetFirstTag(); tag && tag != value.tag; tag = tag->GetNext())
				if (tag->IsInstanceOf(Ttexture)) ++ordinal;
		for (BaseObject *owner = mesh; owner && owner != value.owner; owner = AssignmentParent(owner)) ++depth;
		const String key = value.tag ? String("cache/") + String::IntToString(depth) + String("/") + String::IntToString(Int64(ordinal)) : String("default");
		Int found = -1;
		for (Int i = 0; i < surface.assignments.GetCount(); ++i)
			if (surface.assignments[i].native == native &&
					(native ? surface.assignments[i].tag->GetLink(document) == value.tag : surface.assignments[i].key == key)) { found = i; break; }
		if (found < 0)
		{
            auto& b = surface.assignments.Append() iferr_return;
			b.tag = BaseLink::Alloc(); b.owner = BaseLink::Alloc();
			if (!b.tag || !b.owner) { BaseLink::Free(b.tag); BaseLink::Free(b.owner); return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION); }
			b.id = nextId++; b.key = key; b.native = native;
			found = surface.assignments.GetCount() - 1;
		}
		auto& b = surface.assignments[found];
		if (native) { b.tag->SetLink(value.tag); b.owner->SetLink(value.owner); }
		b.cacheDepth = depth; b.cacheOrdinal = ordinal;
		b.material = MaterialId(value.material) iferr_return;
		return found;
	}
	static void RawMatrix(UChar *p, const Matrix& m)
	{
		PutMatrix(p, m);
		PutFloat(p + 12, m.off.x); PutFloat(p + 28, m.off.y); PutFloat(p + 44, m.off.z);
	}
	// Where the projection axis of a texture tag lives relative to the mesh that renders it.
	enum AxisMode { AXIS_MESH = 0, AXIS_OWNER, AXIS_WORLD, AXIS_PLACED, AXIS_NATIVE, AXIS_NONE };
	Int32 ProjectionAxis(const BindingIdentity& binding, const Surface& surface, PolygonObject *mesh, BaseObject *owner,
		const Matrix& world, Matrix& relative) const
	{
		// The mesh is the owner's own cache (primitive, deformed polygon): the axis is fixed in the mesh and shareable.
		Matrix local;
		Int32 depth = 0;
		BaseObject *step = mesh;
		for (; step && step != owner && depth < 64; ++depth)
		{
			local = step->GetMl() * local;
			step = step->GetUp() ? nullptr : step->GetCacheParent();
		}
		if (step == owner)
		{
			relative = ~local;
			return depth ? AXIS_OWNER : AXIS_MESH;
		}
		if (surface.path != String("source"))
			for (BaseObject *up = visitedRoot; up; up = up->GetUp())
				if (up == owner)
				{
					// The generator or its parent: one projection in world space over everything it produced.
					relative = owner->GetMg();
					return AXIS_WORLD;
				}
		// A tag inside a cache or an instanced hierarchy: its owner was visited on the way down to this mesh.
		if (const Matrix *axisWorld = cacheWorld.FindValue(owner)) { relative = ~world * *axisWorld; return AXIS_PLACED; }
		if (!binding.native) return AXIS_NONE;
		if (world != owner->GetMg()) relative = ~world * owner->GetMg();
		return AXIS_NATIVE;
	}
    // Maxon's GenerateUVW supplies Cubic face mapping. Only the detached tag
    // copy is neutralized: native offset/tiles stay in the existing worker map.
    // No generated UVW tag is inserted in either the source or render document.
    maxon::Result<Bool> CubicUv(Surface& surface, BindingIdentity& binding,
        PolygonObject* mesh, TextureTag* tag, const Matrix& relative, UInt32 ordinal, Bytes& output)
    {
        iferr_scope;
        if (ordinal >= delta::kMaxUvMaps) return false;
        UChar axes[108];
        RawMatrix(axes, tag->GetMl()); RawMatrix(axes + 48, relative);
        PutVector(axes + 96, tag->GetScale());
        UInt64 key = delta::Hash(axes, sizeof(axes), surface.geometryHash);
        key = (key ^ surface.uvStamp ^ UInt64(tag->GetDirty(DIRTYFLAGS::DATA))) * 1099511628211ull;
        key = (key ^ ordinal) * 1099511628211ull;
        if (binding.projectedUv.IsEmpty() || binding.projectionKey != key)
        {
            BaseTag* copy = static_cast<BaseTag*>(tag->GetClone(COPYFLAGS::NONE, nullptr));
            if (!copy) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
            finally { BaseTag::Free(copy); };
            auto* neutral = static_cast<TextureTag*>(copy);
            auto& data = neutral->GetDataInstanceRef();
            data.SetFloat(TEXTURETAG_OFFSETX, 0); data.SetFloat(TEXTURETAG_OFFSETY, 0);
            data.SetFloat(TEXTURETAG_LENGTHX, 1); data.SetFloat(TEXTURETAG_LENGTHY, 1);
            data.SetFloat(TEXTURETAG_TILESX, 1); data.SetFloat(TEXTURETAG_TILESY, 1);
            // SDK opmg/texopmg: object world and texture-owner world. Work in
            // the equivalent mesh-local frame to avoid global Float32 limits.
            UVWTag* generated = GenerateUVW(mesh, Matrix(), neutral, relative, nullptr);
            finally { UVWTag::Free(generated); };
            const auto handle = generated ? generated->GetDataAddressR() : nullptr;
            if (!handle || generated->GetDataCount() != mesh->GetPolygonCount())
            {
                if (!referenceOnly && binding.projectionWarning != key)
                {
                    FeedbackContext context; context.document = document->GetDocumentName().GetString();
                    context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0); context.entity = binding.id;
                    context.path = mesh->GetName() + String(" / ") + tag->GetName();
                    Feedback(FeedbackLevel::Warning, "binding.cubic"_s,
                        "SDK GenerateUVW did not return a complete Cubic polygon domain; the binding remains explicitly unsupported."_s, context);
                    binding.projectionWarning = key;
                }
                return false;
            }
            const UInt64 size = 8 + UInt64(surface.triangleSources.GetCount()) * 24;
            if (size > scene_limits::kMaxSnapshotBytes)
                return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Projected UV map exceeds the transport budget."_s);
            Bytes mapped; mapped.Resize(Int(size)) iferr_return;
            Put32(mapped.GetFirst(), ordinal); Put32(mapped.GetFirst() + 4, 0); // private unnamed map
            for (Int triangle = 0; triangle < surface.triangleSources.GetCount(); ++triangle)
            {
                const auto& source = surface.triangleSources[triangle];
                if (source.polygon >= UInt32(mesh->GetPolygonCount()))
                    return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Projected UV topology changed during capture."_s);
                UVWStruct uv; UVWTag::Get(handle, Int32(source.polygon), uv);
                const Vector corners[4] = {uv.a, uv.b, uv.c, uv.d};
                for (Int corner = 0; corner < 3; ++corner)
                {
                    const auto& value = corners[source.corners[corner]];
                    const Float32 u = Float32(value.x), v = Float32(value.y);
                    if (!delta::Finite(u) || !delta::Finite(v)) return false;
                    delta::WF(mapped.GetFirst() + 8 + triangle * 24 + corner * 8, u);
                    delta::WF(mapped.GetFirst() + 12 + triangle * 24 + corner * 8, v);
                }
            }
            binding.projectedUv.CopyFrom(mapped) iferr_return;
            binding.projectionKey = key;
            if (!referenceOnly)
            {
                FeedbackContext context; context.document = document->GetDocumentName().GetString();
                context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0); context.entity = binding.id;
                context.path = mesh->GetName() + String(" / ") + tag->GetName();
                if (lux::Integer(*tag, TEXTURETAG_UVBUMP))
                    Feedback(FeedbackLevel::Warning, "binding.cubic.bump_uv"_s,
                        "Cubic UV approximation: if Bump/Normal is connected, its separate 'Use UVW for Bump' coordinates are not routed yet; it follows the generated projection."_s, context);
                else FeedbackResolved("binding.cubic.bump_uv"_s, context);
            }
            if (!referenceOnly && (!binding.projectionActive || binding.projectionWarning))
            {
                FeedbackContext context; context.document = document->GetDocumentName().GetString();
                context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0); context.entity = binding.id;
                context.path = mesh->GetName() + String(" / ") + tag->GetName();
                FeedbackResolved("binding.cubic"_s, context);
                Feedback(FeedbackLevel::Info, "binding.cubic"_s,
                    String("source=Cubic; SDK GenerateUVW -> private UVW ordinal=") + String::IntToString(Int32(ordinal)) +
                    String("; original Texture/UVW tags and polygon numbering preserved."), context);
                binding.projectionWarning = 0;
            }
        }
        const Int start = output.GetCount();
        const UInt64 size = UInt64(start) + UInt64(binding.projectedUv.GetCount());
        if (size > scene_limits::kMaxSnapshotBytes)
            return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Combined UV maps exceed the transport budget."_s);
        output.Resize(Int(size)) iferr_return;
        CopyMem(binding.projectedUv.GetFirst(), output.GetFirst() + start, binding.projectedUv.GetCount());
        Put32(output.GetFirst() + 16, delta::R32(output.GetFirst() + 16) + 1);
        return true;
    }
	void ObserveBindingUv(Surface& surface, BindingIdentity& binding, PolygonObject *mesh,
		TextureTag *tag, BaseObject *owner, BaseTag *chosen, UInt32 uv, UInt32 projection, UInt32 flags)
	{
		if (referenceOnly || motionOnly || !::cinecycles::CaptureContext()) return;
		const Bool missing = (flags & (delta::binding::MissingUv | delta::binding::UnresolvedUv)) != 0;
		if (!missing && binding.uvDiagnostic.IsEmpty()) return; // No diagnostic work on the healthy path.
		FeedbackContext context;
		context.document = document->GetDocumentName().GetString();
		context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0);
		context.entity = binding.id; // Stable key even when the source is renamed.
		context.path = "Material Tag UV capture"_s;
		if (!missing)
		{
			if (binding.uvDiagnostic.IsPopulated())
			{
				FeedbackResolved("binding.uv_source"_s, context);
				binding.uvDiagnostic = String();
			}
			return;
		}
		auto label = [](BaseList2D *node) -> String
		{
			if (!node) return String("<none>");
			const String name = node->GetName();
			return name.GetLength() > 96 ? name.SubStr(0, 96) : name;
		};
		const String detail = String("UV capture snapshot: object=") + String::IntToString(Int64(surface.id)) +
			String(" binding=") + String::IntToString(Int64(binding.id)) + String(" mesh='") + label(mesh) +
			String("' tag='") + label(tag) + String("' owner='") + label(owner) +
			String("' owner_is_mesh=") + String::IntToString(owner == mesh ? 1 : 0) +
			String(" identity=") + (binding.native ? String("linked_tag") : String("cache_path")) +
			String(" cache_depth=") + String::IntToString(binding.cacheDepth) +
			String(" tag_ordinal=") + String::IntToString(binding.cacheOrdinal) +
			String(" chosen_uv='") + label(chosen) + String("' chosen_owner='") +
			label(chosen ? chosen->GetObject() : nullptr) + String("' chosen_on_mesh=") +
			String::IntToString(chosen && chosen->GetObject() == mesh ? 1 : 0) +
			String(" chosen_uv_polygons=") + String::IntToString(chosen ? static_cast<UVWTag *>(chosen)->GetDataCount() : 0) +
			String(" selected_uv_ordinal=") +
			String::IntToString(Int64(uv)) + String(" projection=") + String::IntToString(Int64(projection)) +
			String(" metadata_flags=") + String::IntToString(Int64(flags)) + String(" | ") + surface.uvAudit +
			String(" | observation only; worker decides whether the material requires these coordinates.");
		if (detail == binding.uvDiagnostic) return;
		Feedback(FeedbackLevel::Info, "binding.uv_source"_s, detail, context);
		binding.uvDiagnostic = detail;
	}
	maxon::Result<void> BindingFields(Surface& surface, PolygonObject *mesh, const Matrix& world, const Inherited& inheritance)
	{
		BaseTag *diagnosticTag = nullptr;
		iferr_scope_handler
		{
			CaptureFailure("material assignment"_s, String(err.ToString()), mesh, surface.id, nullptr, diagnosticTag);
			return err;
		};
		SceneReadBarrier() iferr_return;
		const UInt64 stamp = AssignmentStamp(mesh);
		if (!surface.assignmentsInitialized || surface.assignmentStamp != stamp)
		{
			Exporter resolver;
			maxon::BaseArray<FaceAssignment> polygons, layers;
			resolver.FaceAssignments(mesh, inheritance, polygons, &layers) iferr_return;
			// A slot is one stack: its top tag plus the slot beneath (M15). Plain tags use the map;
			// the few stacks are found by (tag, slot beneath).
			maxon::HashMap<BaseTag *, UInt32> used;
			struct Stacked { BaseTag *tag; UInt32 under, slot; };
			maxon::BaseArray<Stacked> stacked;
			maxon::BaseArray<UInt32> faceSlots;
			faceSlots.Resize(surface.triangleSources.GetCount()) iferr_return;
			surface.usedAssignments.Reset(); surface.bindings.Reset(); surface.usedUnder.Reset(); surface.slotIds.Reset();
			auto slotOf = [&](const FaceAssignment& assignment, UInt32 under) -> maxon::Result<UInt32>
			{
				iferr_scope;
				if (under == delta::binding::kNoSlot) { if (const UInt32 *slot = used.FindValue(assignment.tag)) return *slot; }
				else for (const auto& s : stacked) if (s.tag == assignment.tag && s.under == under) return s.slot;
				if (surface.usedAssignments.GetCount() >= delta::binding::kMaxSlots)
					return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "More than 4096 assignments on one mesh."_s);
				const Int index = BindingId(surface, mesh, assignment) iferr_return;
				const UInt32 slotIndex = UInt32(surface.usedAssignments.GetCount());
				UInt64 id = surface.assignments[index].id;
				if (under != delta::binding::kNoSlot)
				{
					UInt64 pair[2] = { id, surface.slotIds[under] };
					id = delta::Hash(reinterpret_cast<const unsigned char *>(pair), unsigned(sizeof(pair))) | (UInt64(1) << 63); // never a plain sequential id
				}
				surface.usedAssignments.Append(index) iferr_return;
				surface.usedUnder.Append(under) iferr_return;
				surface.slotIds.Append(id) iferr_return;
				surface.bindings.Append(surface.assignments[index].material) iferr_return;
				if (under == delta::binding::kNoSlot) { used.Insert(assignment.tag, slotIndex) iferr_return; }
				else { stacked.Append(Stacked{ assignment.tag, under, slotIndex }) iferr_return; }
				return slotIndex;
			};
			for (Int face = 0; face < surface.triangleSources.GetCount(); ++face)
			{
				const UInt32 polygon = surface.triangleSources[face].polygon;
				if (polygon >= UInt32(polygons.GetCount())) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION);
				const auto& assignment = polygons[polygon];
				diagnosticTag = assignment.tag;
				if (assignment.below < 0)
				{
					faceSlots[face] = slotOf(assignment, delta::binding::kNoSlot) iferr_return;
					continue;
				}
				// Resolve the stack bottom-up so each slot knows the slot beneath it.
				const FaceAssignment *chain[kMaxTagLayers];
				Int32 depth = 0;
				for (const FaceAssignment *a = &assignment; a && depth < kMaxTagLayers; a = a->below >= 0 ? &layers[a->below] : nullptr)
					chain[depth++] = a;
				UInt32 under = delta::binding::kNoSlot;
				while (depth-- > 0) { under = slotOf(*chain[depth], under) iferr_return; }
				faceSlots[face] = under;
			}
			const UInt64 size = delta::binding::kMapHeader + UInt64(surface.usedAssignments.GetCount()) * delta::binding::kSlot + UInt64(faceSlots.GetCount()) * 4;
			if (size > 256ull * 1024 * 1024) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
			Bytes map; map.Resize(Int(size)) iferr_return;
			ClearMem(map.GetFirst(), map.GetCount());
			Put32(map.GetFirst(), delta::binding::kVersion); Put32(map.GetFirst() + 4, UInt32(faceSlots.GetCount()));
			delta::W64(map.GetFirst() + 8, surface.topology); Put32(map.GetFirst() + 16, UInt32(surface.usedAssignments.GetCount()));
			for (Int slot = 0; slot < surface.usedAssignments.GetCount(); ++slot)
			{
				const auto& b = surface.assignments[surface.usedAssignments[slot]];
				UChar *record = map.GetFirst() + delta::binding::kMapHeader + slot * delta::binding::kSlot;
				delta::W64(record, surface.slotIds[slot]); delta::W64(record + 8, b.material);
			}
			for (Int face = 0; face < faceSlots.GetCount(); ++face)
				Put32(map.GetFirst() + delta::binding::kMapHeader + surface.usedAssignments.GetCount() * delta::binding::kSlot + face * 4, faceSlots[face]);
			Add({ surface.id, delta::Mesh, delta::binding::kMapField }, map.GetFirst(), map.GetCount()) iferr_return;
			surface.assignmentStamp = stamp; surface.assignmentsInitialized = true; surface.metadataInitialized = false;
		}
		const Int slots = surface.usedAssignments.GetCount();
        Bytes outputUvs; outputUvs.CopyFrom(surface.nativeUvs) iferr_return;
        UInt32 nextUv = 0;
        for (BaseTag* candidate = mesh->GetFirstTag(); candidate; candidate = candidate->GetNext())
            if (candidate->IsInstanceOf(Tuvw)) ++nextUv;
		auto& meta = surface.bindingMetadata;
		meta.Resize(delta::binding::kMetaHeader + slots * delta::binding::kRecord) iferr_return;
		ClearMem(meta.GetFirst(), meta.GetCount());
		Put32(meta.GetFirst(), delta::binding::kVersion); Put32(meta.GetFirst() + 4, UInt32(slots));
		UInt32 warningFlags = 0;
		for (Int slot = 0; slot < slots; ++slot)
		{
			auto& b = surface.assignments[surface.usedAssignments[slot]];
			auto *tag = static_cast<TextureTag *>(b.tag->GetLink(document));
			auto *owner = static_cast<BaseObject *>(b.owner->GetLink(document));
			if (!b.native && b.key != String("default"))
			{
				owner = mesh;
				for (Int32 depth = 0; owner && depth < b.cacheDepth; ++depth) owner = AssignmentParent(owner);
				Int32 ordinal = 0;
				for (BaseTag *candidate = owner ? owner->GetFirstTag() : nullptr; candidate; candidate = candidate->GetNext())
					if (candidate->IsInstanceOf(Ttexture) && ordinal++ == b.cacheOrdinal) { tag = static_cast<TextureTag *>(candidate); break; }
			}
            if(tag && !referenceOnly)DiagnosticEntity(b.id,mesh,String("Material Tag '")+tag->GetName()+String("' binding=")+String::IntToString(Int64(b.id)));
			diagnosticTag = tag;
			if (b.key != String("default") && (!tag || !owner))
				return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Assignment source expired; Reload Scene is required."_s);
			UInt32 projection = TEXTURETAG_PROJECTION_UVW, flags = 0, uv = delta::binding::kNoUv;
			BaseTag *chosen = nullptr;
			Float32 uvTransform[4] = { 0, 0, 1, 1 };
			UInt32 layerFlags = 0;
			if (tag)
			{
				projection = UInt32(lux::Integer(*tag, TEXTURETAG_PROJECTION));
				for (BaseTag *next = tag->GetNext(); next && !chosen; next = next->GetNext()) if (next->IsInstanceOf(Tuvw)) chosen = next;
				if (!chosen) chosen = owner->GetTag(Tuvw);
				// LuxC4D LuxUVMapping: q = (uv - offset) * tiles, via GetParameter.
				// Length/Tiles are one scale. No abs(), second scale or V flip.
				const Int32 realIds[] = { TEXTURETAG_OFFSETX, TEXTURETAG_OFFSETY, TEXTURETAG_LENGTHX,
					TEXTURETAG_LENGTHY, TEXTURETAG_TILESX, TEXTURETAG_TILESY };
				const Float realDefaults[] = { 0, 0, 1, 1, 1, 1 };
				Float values[6];
				Bool invalidTransform = false;
				for (Int32 i = 0; i < 6; ++i)
				{
					values[i] = lux::Real(*tag, realIds[i]);
					invalidTransform |= !delta::Finite(Float32(values[i]));
				}
				uvTransform[0] = Float32(values[0]); uvTransform[1] = Float32(values[1]);
				uvTransform[2] = Float32(values[4]); uvTransform[3] = Float32(values[5]);
				invalidTransform |= values[2] == 0 || values[3] == 0 || uvTransform[2] == 0 || uvTransform[3] == 0 ||
					!delta::Finite(-uvTransform[0] * uvTransform[2]) || !delta::Finite(-uvTransform[1] * uvTransform[3]);
				if (invalidTransform)
				{
					// Diagnose only this binding; never serialize NaN or a zero scale.
					uvTransform[0] = uvTransform[1] = 0; uvTransform[2] = uvTransform[3] = 1;
				}
				Bool pending = invalidTransform;
				// M15: Tile off, Side and Seamless are layer flags the worker draws; only Mix stays unsupported.
				const Int32 wordIds[] = { TEXTURETAG_TILE, TEXTURETAG_SEAMLESS, TEXTURETAG_MIX, TEXTURETAG_SIDE };
				const Int32 wordDefaults[] = { 1, 0, 0, TEXTURETAG_SIDE_FRONTANDBACK };
				Int32 words[4];
				for (Int32 i = 0; i < 4; ++i) words[i] = lux::Integer(*tag, wordIds[i]);
				pending |= words[2] != wordDefaults[2];
				layerFlags = (words[0] == 0 ? delta::binding::LayerTileOff : 0u) |
					(words[1] != 0 ? delta::binding::LayerSeamless : 0u) |
					(words[3] == TEXTURETAG_SIDE_FRONT ? delta::binding::LayerFront : 0u) |
					(words[3] == TEXTURETAG_SIDE_BACK ? delta::binding::LayerBack : 0u);
				if (pending)
				{
					flags |= delta::binding::ParametersPending;
					if (!(surface.warningFlags & delta::binding::ParametersPending) && materialDiagnostics.GetLength() < 16000)
					{
						const char *realNames[] = { "Offset U", "Offset V", "Length U", "Length V", "Tiles U", "Tiles V" };
						const char *wordNames[] = { "Tile", "Seamless", "Mix", "Side" };
						String detail = String("Cyclex [X]: Material Tag '") + tag->GetName() +
							String("' on '") + mesh->GetName() + String("': ") + (invalidTransform ? String("invalid UV transform;") : String("unsupported parameters:"));
						for (Int32 i = 0; i < 6; ++i)
							if (invalidTransform && values[i] != realDefaults[i]) detail += String(" ") + String(realNames[i]) +
								String(" [") + String::IntToString(realIds[i]) + String("]=") + String::FloatToString(values[i]);
						for (Int32 i = 2; i < 3; ++i) // Mix only
							if (words[i] != wordDefaults[i]) detail += String(" ") + String(wordNames[i]) +
								String(" [") + String::IntToString(wordIds[i]) + String("]=") + String::IntToString(words[i]);
						MaterialDiagnostic(detail);
					}
				}
			}
			if (!chosen) chosen = mesh->GetTag(Tuvw);
			if (chosen && chosen->GetObject() && chosen->GetObject() != mesh)
			{
				// Generators (Backdrop, primitives, cloned/deformed copies) can carry a placeholder
				// UVW tag while the cache polygon holds the real UV sets in the same order.
				// Map by UVW ordinal; if the cache has fewer sets, use its first one.
				UInt32 index = 0, at = 0;
				for (BaseTag *t = chosen->GetObject()->GetFirstTag(); t; t = t->GetNext())
					if (t->IsInstanceOf(Tuvw)) { if (t == chosen) at = index; ++index; }
				BaseTag *mapped = nullptr;
				UInt32 n = 0;
				for (BaseTag *t = mesh->GetFirstTag(); t; t = t->GetNext())
					if (t->IsInstanceOf(Tuvw)) { if (!mapped || n == at) mapped = t; if (n == at) break; ++n; }
				if (mapped) chosen = mapped;
			}
			UInt32 ordinal = 0;
			for (BaseTag *candidate = mesh->GetFirstTag(); candidate; candidate = candidate->GetNext())
				if (candidate->IsInstanceOf(Tuvw)) { if (candidate == chosen) uv = ordinal; ++ordinal; }
			if (uv == delta::binding::kNoUv) flags |= chosen ? delta::binding::UnresolvedUv : delta::binding::MissingUv;
			else if (!(surface.validUvs & (UInt64(1) << uv))) { uv = delta::binding::kNoUv; flags |= delta::binding::MissingUv; }
			if (projection != TEXTURETAG_PROJECTION_UVW) flags |= delta::binding::ProjectionPending;
			Matrix relative, axis;
			Vector scale(1);
			if (tag) { axis = tag->GetMl(); scale = tag->GetScale(); }
			b.axisMode = AXIS_MESH;
			if (owner && projection != TEXTURETAG_PROJECTION_UVW && projection != TEXTURETAG_PROJECTION_FRONTAL)
			{
				b.axisMode = ProjectionAxis(b, surface, mesh, owner, world, relative);
				// G1: such an axis can differ per placement, so the mesh is not shared. UVW and Frontal use no axis.
				if (b.axisMode == AXIS_PLACED || b.axisMode == AXIS_NATIVE) surface.worldDependent = true;
				if (b.axisMode == AXIS_NONE) flags |= delta::binding::UnresolvedAxis;
			}
            const Bool wasProjected = b.projectionActive;
            Bool projected = false;
            if (tag && owner && projection == TEXTURETAG_PROJECTION_CUBIC && b.axisMode != AXIS_WORLD &&
                !(flags & (delta::binding::ParametersPending | delta::binding::UnresolvedAxis)))
                projected = CubicUv(surface, b, mesh, tag, relative, nextUv, outputUvs) iferr_return;
            b.projectionActive = projected;
            if (projected)
            {
                uv = nextUv++; projection = TEXTURETAG_PROJECTION_UVW;
                flags &= ~(delta::binding::ProjectionPending | delta::binding::MissingUv | delta::binding::UnresolvedUv);
            }
            else if (wasProjected) b.projectedUv.Reset();
			ObserveBindingUv(surface, b, mesh, tag, owner, chosen, uv, projection, flags);
			UChar *record = meta.GetFirst() + delta::binding::kMetaHeader + slot * delta::binding::kRecord;
			delta::W64(record, surface.slotIds[slot]); Put32(record + 8, uv);
			Put32(record + delta::binding::kLayerOffset, layerFlags);
			Put32(record + delta::binding::kUnderOffset, surface.usedUnder[slot]); Put32(record + 12, projection); Put32(record + 16, flags);
			Put32(record + 20, b.axisMode == AXIS_WORLD ? 1 : 0);
			RawMatrix(record + 24, axis); RawMatrix(record + 72, relative); PutVector(record + 120, scale); PutFloat(record + 132, kScale);
			for (Int32 i = 0; i < 4; ++i)
				delta::WF(record + delta::binding::kUvTransformOffset + i * 4, uvTransform[i]);
			warningFlags |= flags;
		}
        if (!delta::ValidUv(outputUvs.GetFirst(), unsigned(outputUvs.GetCount())))
            return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Invalid composed UV map bundle."_s);
        const UInt64 uvHash = delta::Hash(outputUvs.GetFirst(), unsigned(outputUvs.GetCount()));
        if (!surface.uvPublished || surface.publishedUvHash != uvHash)
        {
            Add({surface.id, delta::Mesh, delta::kUvField}, outputUvs.GetFirst(), outputUvs.GetCount()) iferr_return;
            surface.publishedUvHash = uvHash; surface.uvPublished = true;
        }
		const UInt64 hash = delta::Hash(meta.GetFirst(), unsigned(meta.GetCount()));
		if (!surface.metadataInitialized || surface.metadataHash != hash)
		{
			Add({ surface.id, delta::Mesh, delta::binding::kMetaField }, meta.GetFirst(), meta.GetCount()) iferr_return;
			surface.metadataHash = hash; surface.metadataInitialized = true;
			if (!(warningFlags & delta::binding::ParametersPending) && (surface.warningFlags & delta::binding::ParametersPending))
				MaterialDiagnostic(String("Cyclex: Material Tag parameter restriction cleared on '") + mesh->GetName() + String("'."));
			surface.warningFlags = warningFlags;
		}
		return maxon::OK;
	}
	// MoInstance keeps one copy per remembered frame (History Depth). On an object that does not
	// move every copy lands in the same place: coincident surfaces shadow each other, so each
	// rendered frame gets darker until the history is full. The result is rendered as Cinema 4D
	// evaluates it; the warning names the likely intent (one static copy = Instance object).
	maxon::Result<void> WarnMoInstance(BaseObject *object, UInt64 entity)
	{
		iferr_scope;
		if (!object->IsInstanceOf(Omginstance) || !object->GetDeformMode()) return maxon::OK;
		constexpr Int32 kMoInstanceHistoryDepth = 1001; // Object tab "History Depth" (no SDK description header).
		GeData depth;
		if (!object->GetParameter(CreateDescID(DescLevel(kMoInstanceHistoryDepth)), depth, DESCFLAGS_GET::NONE) ||
			depth.GetType() != DA_LONG || depth.GetInt32() <= 1) return maxon::OK;
		for (auto *link : warnedMoInstance) if (link->GetLink(document) == object) return maxon::OK;
		BaseLink *link = BaseLink::Alloc();
		if (!link) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
		link->SetLink(object);
		iferr (warnedMoInstance.Append(link)) { BaseLink::Free(link); return err; }
		const String message = String("MoInstance '") + object->GetName() + String("' has History Depth ") +
			String::IntToString(depth.GetInt32()) + String(": it adds one copy per frame up to that depth. ") +
			String("If its object does not move, the copies overlap and darken each other, so frames differ. ") +
			String("For one static copy use an Instance object.");
		FeedbackContext context;
		context.document = document->GetDocumentName().GetString();
		context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0);
		context.entity = entity; context.path = object->GetName();
		Feedback(FeedbackLevel::Warning, "object.moinstance_history"_s, message, context);
		GePrint(String("Cyclex: ") + message);
		return maxon::OK;
	}
	maxon::Result<void> WarnCompositing(BaseObject *object)
	{
		iferr_scope;
		for (BaseTag *tag = object->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (!tag->IsInstanceOf(Tcompositing)) continue;
			Bool warned = false;
			for (auto *link : warnedCompositing) warned = warned || link->GetLink(document) == tag;
			if (warned) continue;
			if (!compositingDefaults) compositingDefaults = BaseTag::Alloc(Tcompositing);
			if (!compositingDefaults) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
			const auto& actual = tag->GetDataInstanceRef();
			const auto& defaults = compositingDefaults->GetDataInstanceRef();
			const Int32 ids[] = { COMPOSITINGTAG_CASTSHADOW, COMPOSITINGTAG_RECEIVESHADOW,
				COMPOSITINGTAG_SEENBYCAMERA, COMPOSITINGTAG_SEENBYRAYS, COMPOSITINGTAG_SEENBYGI,
				COMPOSITINGTAG_SELFSHADOW, COMPOSITINGTAG_SEENBYTRANSPARENCY, COMPOSITINGTAG_SEENBYREFLECTION,
				COMPOSITINGTAG_SEENBYREFRACTION, COMPOSITINGTAG_SEENBYAO, COMPOSITINGTAG_BACKGROUND,
				COMPOSITINGTAG_BACKGROUND_GI, COMPOSITINGTAG_MATTEOBJECT, COMPOSITINGTAG_AAOVERWRITE,
				COMPOSITINGTAG_ENABLECHN0, COMPOSITINGTAG_ENABLECHN1, COMPOSITINGTAG_ENABLECHN2,
				COMPOSITINGTAG_ENABLECHN3, COMPOSITINGTAG_ENABLECHN4, COMPOSITINGTAG_ENABLECHN5,
				COMPOSITINGTAG_ENABLECHN6, COMPOSITINGTAG_ENABLECHN7, COMPOSITINGTAG_ENABLECHN8,
				COMPOSITINGTAG_ENABLECHN9, COMPOSITINGTAG_ENABLECHN10, COMPOSITINGTAG_ENABLECHN11 };
			Bool nondefault = false;
			for (Int32 id : ids) nondefault = nondefault || actual.GetBool(id, defaults.GetBool(id)) != defaults.GetBool(id);
			if (!nondefault) continue;
			BaseLink *link = BaseLink::Alloc();
			if (!link) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
			link->SetLink(tag);
			iferr (warnedCompositing.Append(link)) { BaseLink::Free(link); return err; }
			GePrint(String("Cyclex: non-default Compositing Tag on '") + object->GetName() +
				String("' is ignored. Use Cyclex Object Tag overrides; nothing was converted."));
		}
		return maxon::OK;
	}
	Inherited Inheritance(BaseObject *object) const
	{
		Inherited state;
		Bool foundVisibility = false, foundMaterial = false;
		state.objectProperties = ResolveObjectSettings(object);
		for (BaseObject *parent = object; parent; parent = AssignmentParent(parent))
		{
			const Int32 mode = parent->GetRenderMode();
			if (!foundVisibility && mode != MODE_UNDEF)
			{
				state.visible = mode == MODE_ON;
				foundVisibility = true;
			}
			const LayerData *layer = parent->GetLayerData(document);
			if (layer && !layer->render)
				state.layerExcluded = true;
			if (!foundMaterial)
				for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
					if (tag->IsInstanceOf(Ttexture) && !lux::Text(*tag, TEXTURETAG_RESTRICTION).IsPopulated() &&
							static_cast<TextureTag *>(tag)->GetMaterial())
					{
						state.material = static_cast<TextureTag *>(tag)->GetMaterial();
						foundMaterial = true;
					}
		}
		state.excluded = state.layerExcluded || state.objectProperties.excluded;
		return state;
	}
	maxon::Result<void> Geometry(Surface& surface, PolygonObject *mesh, const Inherited& inheritance)
	{
		iferr_scope_handler
		{
			CaptureFailure("geometry capture"_s, String(err.ToString()), mesh, surface.id);
			return err;
		};
		SceneReadBarrier() iferr_return;
		Exporter exporter;
		exporter.document = document;
		exporter.ocio = ocio;
		exporter.renderInit.Init(document);
		exporter.stableSlots = true;
		exporter.materialReferencesOnly = true;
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
		++stats.geometry;
		if (!points || !faces)
		{
			if (surface.renderable && surface.topology) ++stats.topologyChanges;
			surface.renderable = false;
			surface.topology = 0;
			surface.triangleSources.Reset();
			surface.bindings.Reset();
			surface.usedAssignments.Reset(); surface.usedUnder.Reset(); surface.slotIds.Reset();
			surface.bindingMetadata.Reset();
			surface.validUvs = 0;
            surface.nativeUvs.Reset(); surface.uvPublished = false; surface.attributePublished = false;
			surface.attributeInitialized = false;
			surface.uvInitialized = false;
			surface.assignmentsInitialized = false;
			surface.metadataInitialized = false;
			surface.subdivisionInitialized = false; surface.subdivisionPublished = false;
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
		const UInt64 size = 16 + UInt64(points) * 12 + UInt64(faces) * 60;
		if (size > scene_limits::kMaxSnapshotBytes)
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Changed mesh exceeds the 1 GiB geometry limit."_s);
		bytes.Resize(Int(size)) iferr_return;
		UChar *data = bytes.GetFirst();
		ClearMem(data, bytes.GetCount());
		Put32(data, UInt32(points));
		Put32(data + 4, UInt32(faces));
		const Int indices = 16 + points * 12, shading = indices + faces * 12;
		const auto packPoint = [&](Int i) { PutVector(data + 16 + i * 12, exporter.points[i]); };
		const auto packFace = [&](Int i)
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
		};
		// Blocks, not single elements: one job call per element would cost more than the copy.
		constexpr Int kBlock = 8192;
		maxon::ParallelFor::Dynamic(Int(0), (points + kBlock - 1) / kBlock, [&](Int block)
		{
			for (Int i = block * kBlock; i < Min(points, (block + 1) * kBlock); ++i) packPoint(i);
		});
		maxon::ParallelFor::Dynamic(Int(0), (faces + kBlock - 1) / kBlock, [&](Int block)
		{
			for (Int i = block * kBlock; i < Min(faces, (block + 1) * kBlock); ++i) packFace(i);
		});
		delta::W64(data + 8, delta::Hash(data + indices, unsigned(faces * 12), delta::Hash(data, 8)));
		Add({ surface.id, delta::Mesh, 1 }, data, bytes.GetCount()) iferr_return;
        surface.geometryHash = FoldHash(data, bytes.GetCount());
		const UInt64 topology = delta::R64(data + 8);
		if (surface.initialized && surface.topology != topology) ++stats.topologyChanges;
		surface.topology = topology;
		surface.triangleSources.Reset();
		for (const auto& source : exporter.triangleSources)
			{ surface.triangleSources.Append(source) iferr_return; }
		surface.uvInitialized = false;
		surface.attributeInitialized = false;
		surface.subdivisionInitialized = false; // the triangle map follows every geometry capture
		surface.assignmentsInitialized = false;
		surface.bindings.Reset();
		for (UInt64 id : slots)
			{ surface.bindings.Append(id) iferr_return; }
		surface.renderable = true;
		return maxon::OK;
	}

    void ParticleDiagnostic(Root& root, BaseObject *object, const String& reason)
    {
        if (referenceOnly || reason == root.particleWarning) return;
        FeedbackContext context;
        context.document = document->GetDocumentName().GetString();
        context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0);
        context.entity = root.id;
        context.path = object->GetName();
        if (reason.IsPopulated()) Feedback(FeedbackLevel::Warning,"particle.capture"_s,reason,context);
        else FeedbackResolved("particle.capture"_s,context);
        root.particleWarning = reason;
        root.particleContext = context;
    }
    maxon::Result<void> RetireParticles(Root& root)
    {
        iferr_scope;
        if (root.particleKnown) { Word(delta::Particle, root.id, 0, 0) iferr_return; }
        root.particleOn = false;
        root.particleBytes = 0;
        return maxon::OK;
    }
    // Matrix/property-only updates also run in the existing Draw observer.
    // No particle channel or material graph access is permitted on that path.
    maxon::Result<void> ParticleObjectFields(Root& root, BaseObject *object, const Inherited& inheritance)
    {
        iferr_scope;
        namespace f = delta::particle;
        UChar matrix[48]; PutMatrix(matrix,object->GetMg());
        if (!delta::ValidScalar({root.id,delta::Particle,f::Transform},matrix,sizeof(matrix)))
        {
            // Retirement/diagnostics are completed by the next safe data poll.
            if (!motionOnly)
            {
                ParticleDiagnostic(root,object,"Particle group skipped: non-invertible/non-finite transform."_s);
                RetireParticles(root) iferr_return;
            }
            return maxon::OK;
        }
        Add({root.id,delta::Particle,f::Transform},matrix,sizeof(matrix)) iferr_return;
        const auto& props = inheritance.objectProperties;
        Word(delta::Particle,root.id,f::Visible,inheritance.visible && !inheritance.excluded ? 1 : 0) iferr_return;
        Word(delta::Particle,root.id,f::Rays,props.rays) iferr_return;
        Word(delta::Particle,root.id,f::Holdout,props.holdout ? 1 : 0) iferr_return;
        Word(delta::Particle,root.id,f::PassId,props.passId) iferr_return;
        Word(delta::Particle,root.id,f::LightGroup,props.lightGroup) iferr_return;
        if(offline){motionFlags.Insert(root.id,props.motionTransform?1u:0u) iferr_return;}
        UChar terminator[8];
        PutFloat(terminator,props.terminatorGeometry); PutFloat(terminator+4,props.terminatorShading);
        Add({root.id,delta::Particle,f::Terminator},terminator,sizeof(terminator)) iferr_return;
        return maxon::OK;
    }
    maxon::Result<void> ParticleFields(Root& root, BaseObject *object, const Inherited& inheritance)
    {
        iferr_scope;
        namespace f = delta::particle;
        root.particleKnown = true;
        Int32 mode = CC_OBJECT_PARTICLE_MODE_OPTIMIZED_SPHERES;
        Float radiusScale = 1;
        // A tag on an ancestor is not an implicit particle override. This
        // group applies only to the Particle Group that owns the enabled tag.
        if (auto *tag = object->GetTag(kCinecyclesObjectTagId))
        {
            const auto& data = tag->GetDataInstanceRef();
            if (data.GetBool(CC_TAG_ENABLED,true) && data.GetBool(CC_OBJECT_OVERRIDE_PARTICLES,false))
            {
                mode = data.GetInt32(CC_OBJECT_PARTICLE_MODE,0);
                radiusScale = data.GetFloat(CC_OBJECT_PARTICLE_RADIUS_SCALE,1);
            }
        }
        if (mode == CC_OBJECT_PARTICLE_MODE_DISABLED)
        {
            ParticleDiagnostic(root,object,String());
            return RetireParticles(root);
        }
        if (!f::SupportedMode(unsigned(mode)))
        {
            ParticleDiagnostic(root,object,String("Particle group skipped: unsupported mode ") + String::IntToString(mode) +
                String(" [X]. Custom Objects, Point and Quad Instances are not implemented; no sphere fallback was applied."));
            return RetireParticles(root);
        }
        UChar scalar[4]; PutFloat(scalar,Float32(radiusScale));
        if (!delta::ValidScalar({root.id,delta::Particle,f::RadiusScale},scalar,sizeof(scalar)))
        {
            ParticleDiagnostic(root,object,"Particle group skipped: radius scale must be finite and within 0.001..100."_s);
            return RetireParticles(root);
        }
        UChar matrix[48]; PutMatrix(matrix,object->GetMg());
        if (!delta::ValidScalar({root.id,delta::Particle,f::Transform},matrix,sizeof(matrix)))
        {
            ParticleDiagnostic(root,object,"Particle group skipped: non-invertible/non-finite transform."_s);
            return RetireParticles(root);
        }
        auto *group = static_cast<ParticleGroupObject *>(object);
        const auto positions = group->GetParticlePositionsR();
        const Int count = positions.GetCount();
        if (!count) { ParticleDiagnostic(root,object,String()); return RetireParticles(root); }
        if (count < 0 || UInt64(count) > f::kMaxCount)
        {
            ParticleDiagnostic(root,object,String("Particle group skipped before allocation: count=") + String::IntToString(count) +
                String(" exceeds 1,048,576 particles/group. No truncation."));
            return RetireParticles(root);
        }
        // Include newly discovered author materials in the pending scene budget.
        const UInt64 material = MaterialId(inheritance.material) iferr_return;
        // Check limits and the total budget BEFORE allocating/copying any channel.
        const UInt64 bytes = UInt64(count)*32 + 512;
        UInt64 particleBytes = bytes;
        for (const auto& other : roots)
            if (other.id != root.id && other.active) particleBytes += other.particleBytes;
        UInt64 sceneBytes = delta::kHeader;
        if (mailbox && !mailbox->SceneBytesExcludingParticle(root.id,sceneBytes))
            return maxon::OK; // Preserve last ready cloud; retry in the next safe data poll.
        for (const auto& update : updates)
            if (update.key.kind != delta::Particle || update.key.id != root.id)
                sceneBytes += UInt64(update.data.GetCount()) + delta::kOperation;
        if (count > f::kMaxCount || particleBytes > f::kMaxCaptureBytes ||
            sceneBytes + bytes > scene_limits::kMaxSnapshotBytes)
        {
            ParticleDiagnostic(root,object,String("Particle group skipped before allocation: count=") + String::IntToString(count) +
                String("; limits: 1,048,576 particles/group, 64 MiB particle payload, 1 GiB scene. No truncation."));
            return RetireParticles(root);
        }
        const auto radii = group->GetParticleRadiiR();
        const auto colors = group->GetParticleColorsR();
        if ((radii.GetCount() && radii.GetCount() != count) || (colors.GetCount() && colors.GetCount() != count))
        {
            ParticleDiagnostic(root,object,"Particle group skipped: channel count differs from position count; evaluated data may be stale."_s);
            return RetireParticles(root);
        }
        // Validate the exact Float32 values sent to the receiver before publishing.
        for (Int i = 0; i < count; ++i)
        {
            const auto& position = positions[i];
            const Float32 radius = Float32((radii.GetCount() ? radii[i] : 1.0f)*kScale);
            Bool valid = delta::Finite(Float32(position.x*kScale)) && delta::Finite(Float32(position.y*kScale)) &&
                delta::Finite(Float32(position.z*kScale)) && delta::Finite(radius) && radius >= 0 &&
                delta::Finite(radius*Float32(radiusScale));
            if (colors.GetCount())
            {
                const auto& c = colors[i];
                valid = valid && delta::Finite(c.r) && delta::Finite(c.g) && delta::Finite(c.b) && delta::Finite(c.a) &&
                    c.r >= 0 && c.g >= 0 && c.b >= 0 && c.a >= 0 && c.a <= 1;
            }
            if (!valid)
            {
                ParticleDiagnostic(root,object,String("Particle group skipped: invalid position/radius/RGBA at particle ") + String::IntToString(i));
                return RetireParticles(root);
            }
        }
        // Optional SDK channels are materialized as explicit defaults on every
        // capture. Losing a channel therefore replaces the previous array too.
        maxon::BaseArray<UChar> positionsBytes, radiiBytes, colorsBytes;
        positionsBytes.Resize(count*12) iferr_return;
        radiiBytes.Resize(count*4) iferr_return;
        colorsBytes.Resize(count*16) iferr_return;
        for (Int i = 0; i < count; ++i)
        {
            PutVector(positionsBytes.GetFirst()+i*12,positions[i]*kScale);
            PutFloat(radiiBytes.GetFirst()+i*4,(radii.GetCount() ? radii[i] : 1.0f)*kScale);
            UChar *c = colorsBytes.GetFirst()+i*16;
            // ColorA32 is floating point RGBA, not integer bytes. No /255,
            // display gamma or extra display transform belongs in this capture.
            PutFloat(c,colors.GetCount() ? colors[i].r : 1.0f);
            PutFloat(c+4,colors.GetCount() ? colors[i].g : 1.0f);
            PutFloat(c+8,colors.GetCount() ? colors[i].b : 1.0f);
            PutFloat(c+12,colors.GetCount() ? colors[i].a : 1.0f);
        }
        UChar materialBytes[8]; delta::W64(materialBytes,material);
        Add({root.id,delta::Particle,f::Position},positionsBytes.GetFirst(),positionsBytes.GetCount()) iferr_return;
        Add({root.id,delta::Particle,f::Radius},radiiBytes.GetFirst(),radiiBytes.GetCount()) iferr_return;
        Add({root.id,delta::Particle,f::Color},colorsBytes.GetFirst(),colorsBytes.GetCount()) iferr_return;
        Add({root.id,delta::Particle,f::Material},materialBytes,sizeof(materialBytes)) iferr_return;
        Word(delta::Particle,root.id,f::Count,UInt32(count)) iferr_return;
        Word(delta::Particle,root.id,f::Version,f::kVersion) iferr_return;
        Word(delta::Particle,root.id,f::Mode,UInt32(mode)) iferr_return;
        Add({root.id,delta::Particle,f::RadiusScale},scalar,sizeof(scalar)) iferr_return;
        ParticleObjectFields(root,object,inheritance) iferr_return;
        Word(delta::Particle,root.id,f::Present,1) iferr_return;
        root.particleOn = true;
        root.particleBytes = bytes;
        String warning;
        if (mode == CC_OBJECT_PARTICLE_MODE_SPHERE_INSTANCES)
            warning = "Sphere Instances uses Cycles native PointCloud spheres (equivalent geometry); custom prototypes are not applied."_s;
        if (!inheritance.material)
            warning += String(warning.IsEmpty() ? "" : " | ") + String("No assigned material: neutral material used. Create Cyclex Particle Material in the Materials menu and assign it explicitly to the particle group.");
        ParticleDiagnostic(root,object,warning);
        return maxon::OK;
    }

    maxon::Result<Bool> SurfaceTransform(Surface& surface,PolygonObject *mesh,const Matrix& matrix,const String& cachePath)
    {
        iferr_scope;
        UChar bytes[48];PutMatrix(bytes,matrix);
        const Bool valid=delta::ValidScalar({surface.id,delta::Object,1},bytes,sizeof(bytes));
        if(!valid)
        {
            // Use exactly the receiver's Float32 contract before inverse axes,
            // bindings or a matrix operation can enter the transaction. A single
            // unusable object is retired; camera/protocol validation stays strict.
            Word(delta::Object,surface.id,0,0) iferr_return;
            surface.renderable=false;surface.initialized=false;
            surface.uvInitialized=false;surface.attributeInitialized=false;surface.assignmentsInitialized=false;surface.metadataInitialized=false;
            surface.subdivisionInitialized=false;surface.subdivisionPublished=false;
            surface.transformUnavailable=true;
        }
        if((!valid || surface.transformUnavailable) && !referenceOnly && ::cinecycles::CaptureContext())
        {
            FeedbackContext context;context.document=document->GetDocumentName().GetString();
            context.epoch=mailbox?mailbox->Epoch():(offline?1:0);context.entity=surface.id;
            context.path=mesh->GetName()+String(" / cache=")+cachePath;
            BaseObject *parent=AssignmentParent(mesh);
            for(Int depth=0;parent && depth<64;++depth,parent=AssignmentParent(parent))
            {
                context.path=parent->GetName()+String("/")+context.path;
                if(context.path.GetLength()>4096)break;
            }
            if(!valid)
            {
                String message=String("Surface skipped: invalid/non-invertible Float32 transform. entity=")+
                    String::IntToString(Int64(surface.id))+String(" type=")+String::IntToString(mesh->GetType())+
                    String(" cache=")+cachePath+String(" frame=")+String::IntToString(document->GetTime().GetFrame(document->GetFps()))+String(" matrix=[");
                for(UInt32 offset=0;offset<48;offset+=4)
                    message+=(offset?String(","):String())+String::FloatToString(delta::RF(bytes+offset));
                message+=String("]; source unchanged; other objects remain active.");
                Feedback(FeedbackLevel::Warning,"object.transform"_s,message,context);
            }
            else if(surface.transformUnavailable)
            {
                FeedbackResolved("object.transform"_s,context);
                Feedback(FeedbackLevel::Info,"object.transform.restored"_s,
                    "Transform valid again; full object state is recaptured after the prior tombstone."_s,context);
            }
        }
        if(valid)surface.transformUnavailable=false;
        return valid;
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
		if (root.surfaceCursor < root.surfaces.GetCount() && root.surfaces[root.surfaceCursor].path == path)
			surface = &root.surfaces[root.surfaceCursor];
		else if (const Int *known = root.surfaceLookup.FindValue(path))
			surface = &root.surfaces[*known];
		if (surface)
		{
			const Int next = Int(surface - root.surfaces.GetFirst()) + 1;
			root.surfaceCursor = next < root.surfaces.GetCount() ? next : 0;
		}
		if (motionOnly)
		{
			// A replaced cache is reconciled by the data observer. Do not reuse a
			// retired mesh ID or inspect its tag/point buffers from Draw.
			if (!surface || !surface->initialized || mesh != surface->identity || !surface->renderable)
				return maxon::OK;
            const Bool valid=SurfaceTransform(*surface,mesh,matrix,path) iferr_return;
            if(!valid)return maxon::OK;
			if (surface->matrix != matrix)
			{
				MatrixField(surface->id, matrix) iferr_return;
				surface->matrix = matrix;
				root.lastChange = GetTickCount64();
			}
			MotionBindings(*surface, mesh, matrix) iferr_return;
			RecordPlacement(root, *surface, matrix) iferr_return;
			return maxon::OK;
		}
		// Final render only: a surface hidden for every ray (editor/render visibility, layer, Cyclex Exclusion;
		// the same predicate as Object field 2) is not exported at all. Skipping happens before the prototype
		// registration and before Geometry(), and no Object record is written, so the worker validates a scene
		// without it. Ray-visibility subsets (camera off, shadows on) are NOT hidden and stay exported.
		if (offline && !referenceOnly && !surface)
		{
			const auto hidden = ResolveObjectSettings(mesh, inheritance.objectProperties);
			if (!inheritance.visible || inheritance.layerExcluded || hidden.excluded)
			{
				++stats.skippedHidden;
				stats.skippedHiddenBytes += UInt64(16) + UInt64(mesh->GetPointCount()) * 12 + UInt64(mesh->GetPolygonCount()) * 60;
				return maxon::OK;
			}
		}
		if (!surface)
		{
			Surface& item = root.surfaces.Append() iferr_return;
			item.path = path;
			root.surfaceLookup.Insert(path, root.surfaces.GetCount() - 1) iferr_return;
			item.type = mesh->GetType();
			// A replacement cache gets fresh IDs; never resurrect a retired path
			// with stale Mesh/UV/binding fields. Native first capture keeps root.id.
			item.id = path == String("source") && !root.initialized ? root.id : nextId++;
			surface = &item;
		}
        DiagnosticEntity(surface->id,mesh,path);
        const Bool transformValid=SurfaceTransform(*surface,mesh,matrix,path) iferr_return;
        if(!transformValid)return maxon::OK;
		if (surface->initialized && surface->matrix != matrix)
			root.lastChange = GetTickCount64();
		const UInt32 dirty = mesh->GetDirty(DIRTYFLAGS::DATA);
		const UInt32 cacheDirty = mesh->GetDirty(DIRTYFLAGS::CACHE);
		const UInt64 tagStamp = Tags(mesh);
		// G1: a repeated visit of the same polygon in this root (Instance, Multi-Instance,
		// render-instance Cloner/Matrix) shares the first visit's Mesh/UV/binding fields.
		// Only Object fields cross the wire; Cycles instances the shared geometry.
		const Int self = Int(surface - root.surfaces.GetFirst());
		Surface *owner = nullptr;
		const Int *prototype = root.prototypes.FindValue(mesh);
		Bool prototypeValid = false;
		if (prototype && *prototype >= 0 && *prototype < root.surfaces.GetCount() && *prototype != self)
		{
			Surface& candidate = root.surfaces[*prototype];
			prototypeValid = candidate.source == 0 && candidate.initialized && candidate.identity == mesh &&
				candidate.points == mesh->GetPointCount() && candidate.faces == mesh->GetPolygonCount();
			if (prototypeValid && candidate.renderable && !candidate.worldDependent && candidate.inheritedMaterial == inheritance.material &&
					candidate.dirty == dirty && candidate.cacheDirty == cacheDirty && candidate.tags == tagStamp)
				owner = &candidate;
		}
		UInt64 content = 0, chain = 0;
		if (!owner && !prototypeValid && !offline && !referenceOnly && mesh->GetPointCount() >= 32 && path.GetLength() > 1 && path[0] == 'c')
		{
			chain = ChainStamp(mesh);
			const Bool same = surface->initialized && surface->contentKey && chain == surface->chainStamp && mesh == surface->identity &&
				dirty == surface->dirty && cacheDirty == surface->cacheDirty && tagStamp == surface->tags &&
				surface->inheritedMaterial == inheritance.material &&
				mesh->GetPointCount() == surface->points && mesh->GetPolygonCount() == surface->faces;
			content = same ? surface->contentKey : MeshContentKey(mesh, inheritance.material);
			if (const Int *known = content ? root.contentOwners.FindValue(content) : nullptr)
				if (*known < self) // Already visited in this pass, so its key is current.
				{
					Surface& candidate = root.surfaces[*known];
					if (candidate.contentKey == content && candidate.initialized && candidate.renderable && candidate.source == 0 &&
							!candidate.worldDependent && candidate.points == mesh->GetPointCount() && candidate.faces == mesh->GetPolygonCount())
						owner = &candidate;
				}
		}
		if (owner)
		{
			if (surface->source != owner->id) root.lastChange = GetTickCount64();
			surface->source = owner->id;
			surface->renderable = owner->renderable;
			++stats.instancedSurfaces;
		}
		else
		{
			const Bool wasInstance = surface->source != 0;
			surface->source = 0;
			if (!surface->initialized || wasInstance || forceGeometry || mesh != surface->identity || dirty != surface->dirty || cacheDirty != surface->cacheDirty ||
					tagStamp != surface->tags || mesh->GetPointCount() != surface->points ||
					mesh->GetPolygonCount() != surface->faces)
			{
				// Dirty counters are noisy (undo, regeneration, selection changes): if the real
				// SDK inputs are byte-identical to the last successful capture, keep the published
				// Mesh/UV/binding fields and skip Exporter.Do and the repack/resend entirely.
				const UInt64 inputHash = MeshInputHash(mesh, inheritance.material);
				const Bool unchanged = inputHash && surface->initialized && !wasInstance && !forceGeometry && mesh == surface->identity &&
					surface->inputHash == inputHash && mesh->GetPointCount() == surface->points && mesh->GetPolygonCount() == surface->faces;
				if (unchanged)
					++stats.skippedGeometry;
				else
				{
					surface->inputHash = 0;
					Geometry(*surface, mesh, inheritance) iferr_return;
					surface->inputHash = inputHash;
					root.lastChange = GetTickCount64();
				}
			}
			if (surface->renderable)
			{
				UvFields(*surface, mesh) iferr_return;
				AttributeFields(*surface, mesh) iferr_return;
				SubdivisionField(*surface, mesh) iferr_return;
				BindingFields(*surface, mesh, matrix, inheritance) iferr_return;
			}
			if (content)
			{
				if (Int *entry = root.contentOwners.FindValue(content)) *entry = self;
				else { root.contentOwners.Insert(content, self) iferr_return; }
			}
			if (!prototypeValid)
			{
				if (Int *entry = root.prototypes.FindValue(mesh)) *entry = self;
				else { root.prototypes.Insert(mesh, self) iferr_return; }
			}
		}
		surface->contentKey = content;
		surface->chainStamp = chain;
		surface->inheritedMaterial = inheritance.material;
		if (!surface->initialized || matrix != surface->matrix)
			{ MatrixField(surface->id, matrix) iferr_return; }
		const auto props = ResolveObjectSettings(mesh, inheritance.objectProperties);
		// Native render/layer gates remain separate; a local Exclusion override
		// may re-enable a child under an excluded Cinecycles parent.
		const UInt32 visible = inheritance.visible && !inheritance.layerExcluded && !props.excluded ? 1 : 0;
		// Thousands of clones repeat the same values on every visit: queue the Object fields only when one changed.
		// The state is trusted only for an initialized surface; a retired one starts again with all fields.
		UChar state[44]{};
		Put32(state, surface->renderable ? 1 : 0);
		Put32(state + 4, visible);
		Put32(state + 8, props.rays);
		Put32(state + 12, props.holdout ? 1 : 0);
		Put32(state + 16, props.passId);
		Put32(state + 20, props.lightGroup);
		PutFloat(state + 24, props.terminatorGeometry);
		PutFloat(state + 28, props.terminatorShading);
		delta::W64(state + 32, surface->source ? surface->source : surface->id);
		const Bool publish = !surface->initialized || !surface->objectPublished || memcmp(state, surface->objectState, sizeof(state)) != 0;
		if (publish)
		{
			surface->objectPublished = false;
			Word(delta::Object, surface->id, 0, surface->renderable ? 1 : 0) iferr_return;
			Word(delta::Object, surface->id, 2, visible) iferr_return;
			Word(delta::Object, surface->id, 3, props.rays) iferr_return;
			Word(delta::Object, surface->id, 4, props.holdout ? 1 : 0) iferr_return;
			Word(delta::Object, surface->id, 5, props.passId) iferr_return;
			Word(delta::Object, surface->id, extra::kObjectField, props.lightGroup) iferr_return; // emissive geometry light group
			Add({ surface->id, delta::Object, 6 }, state + 24, 4) iferr_return;
			Add({ surface->id, delta::Object, 7 }, state + 28, 4) iferr_return;
			Add({ surface->id, delta::Object, delta::kInstanceField }, state + 32, 8) iferr_return;
			CopyMem(state, surface->objectState, sizeof(state));
			surface->objectPublished = true;
		}
		{
			// Light linking: a new, republished or re-linked surface takes its root's receiver set.
			const UInt64 link = UInt64(root.receiverSet);
			if (surface->linkSent != link || (publish && link))
				{ LinkField(*surface, link) iferr_return; }
		}
		if (offline) { motionFlags.Insert(surface->id, (props.motionTransform ? 1u : 0u) | (props.motionDeform ? 2u : 0u)) iferr_return; }
		surface->identity = mesh;
		surface->dirty = dirty;
		surface->cacheDirty = cacheDirty;
		surface->tags = tagStamp;
		surface->points = mesh->GetPointCount();
		surface->faces = mesh->GetPolygonCount();
		surface->matrix = matrix;
		surface->initialized = true;
		if (surface->renderable) { RecordPlacement(root, *surface, matrix) iferr_return; }
		return maxon::OK;
	}
	#include "scene_generated_lights.inc"
	// G1: Instance / Multi-Instance geometry (also render-instance Cloner/Matrix caches). The reference
	// root is placed at the instance matrix; repeated polygons share Mesh fields in SurfaceNode.
	static constexpr Int kMaxRootSurfaces = 262144;
	// IPR: a Multi-Instance reads its reference once and sends the other placements as one matrix array per
	// surface. SurfaceNode records each accepted surface while recordDepth is set; nested instances multiply.
	struct Placement
	{
		Int surface = 0;
		Matrix world;
	};
	maxon::BaseArray<Placement> placements;
	Int recordDepth = 0;
	BaseObject *visitedRoot = nullptr; // Valid for one visit only.
	maxon::HashMap<const BaseObject *, Matrix> cacheWorld; // Evaluated owners of texture tags in the visited root.
	maxon::Result<void> RecordPlacement(Root& root, const Surface& surface, const Matrix& world)
	{
		iferr_scope;
		if (recordDepth <= 0) return maxon::OK;
		Placement& item = placements.Append() iferr_return;
		item.surface = Int(&surface - root.surfaces.GetFirst());
		item.world = world;
		return maxon::OK;
	}
	maxon::Result<void> FlushPlacements(Root& root, Int start)
	{
		iferr_scope;
		Int placed = 0;
		maxon::HashMap<Int, Int> slots;
		maxon::BaseArray<Bytes> arrays;
		maxon::BaseArray<Int> owners;
		for (Int i = start; i < placements.GetCount(); ++i)
		{
			const Placement& item = placements[i];
			const Int *slot = slots.FindValue(item.surface);
			if (!slot)
			{
				// The first placement is the surface's own Object matrix.
				slots.Insert(item.surface, arrays.GetCount()) iferr_return;
				owners.Append(item.surface) iferr_return;
				Bytes& head = arrays.Append() iferr_return;
				head.Resize(8) iferr_return;
				continue;
			}
			Bytes& bytes = arrays[*slot];
			UChar matrix[48];
			PutMatrix(matrix, item.world);
			// A hidden clone can have a zero scale: it is simply not placed.
			if (!delta::ValidScalar({ 1, delta::Object, 1 }, matrix, sizeof(matrix))) continue;
			const Int at = bytes.GetCount();
			bytes.Resize(at + 48) iferr_return;
			CopyMem(matrix, bytes.GetFirst() + at, 48);
			++placed;
		}
		root.placed = Max(root.placed, placed);
		for (Int i = 0; i < arrays.GetCount(); ++i)
		{
			Bytes& bytes = arrays[i];
			Surface& surface = root.surfaces[owners[i]];
			const UInt32 count = UInt32((bytes.GetCount() - 8) / 48);
			Put32(bytes.GetFirst(), delta::kArrayVersion);
			Put32(bytes.GetFirst() + 4, count);
			const UInt64 hash = FoldHash(bytes.GetFirst(), bytes.GetCount()) | 1;
			if (hash == surface.arrayHash || (!count && !surface.arrayHash)) continue;
			Add({ surface.id, delta::Object, delta::kArrayField }, bytes.GetFirst(), bytes.GetCount()) iferr_return;
			surface.arrayHash = hash;
			root.lastChange = GetTickCount64();
		}
		return maxon::OK;
	}
	maxon::Result<void> MultiInstance(Root& root, BaseObject *source, InstanceObject *instance, const Matrix& placement, const Matrix& sourceLocal,
		const String& path, const Inherited& inheritance, UInt64& signature, Bool forceGeometry, Bool layoutOnly)
	{
		iferr_scope;
		const UInt count = instance->GetInstanceCount();
		if (!count) return maxon::OK;
		const auto world = [&](UInt i) { return placement * instance->GetInstanceMatrix(i) * sourceLocal; };
		UInt base = 0;
		for (UInt i = 0; i < count; ++i)
		{
			UChar bytes[48];
			PutMatrix(bytes, world(i));
			if (delta::ValidScalar({ 1, delta::Object, 1 }, bytes, sizeof(bytes))) { base = i; break; }
		}
		const Matrix first = world(base);
		const Bool outer = recordDepth == 0;
		if (outer && !layoutOnly) placements.Flush();
		const Int start = placements.GetCount();
		{
			++recordDepth;
			finally { --recordDepth; };
			CacheTree(root, source, first, path + String("/instance/0"), inheritance, signature, forceGeometry, layoutOnly, true) iferr_return;
		}
		if (layoutOnly) return maxon::OK;
		const Int end = placements.GetCount();
		if (end == start) return maxon::OK;
		for (Int k = start; k < end; ++k)
			if (root.surfaces[placements[k].surface].worldDependent)
			{
				// Found by the first visit; the next one sees another layout and reads every placement on its own.
				root.perPlacement = true;
				root.signature = 0;
				QueueRecent(root, GetTickCount64()) iferr_return;
				return maxon::OK;
			}
		if (UInt64(end - start) * UInt64(count) + UInt64(start) > UInt64(delta::kMaxArray))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, String("Multi-Instance '") + instance->GetName() +
				String("' exceeds 1000000 placed meshes."));
		const Matrix inverse = ~first;
		placements.EnsureCapacity(start + (end - start) * Int(count)) iferr_return;
		for (UInt i = 0; i < count; ++i)
		{
			if (i == base) continue;
			const Matrix relative = world(i) * inverse;
			for (Int k = start; k < end; ++k)
			{
				const Placement source0 = placements[k];
				Placement& item = placements.Append() iferr_return;
				item.surface = source0.surface;
				item.world = relative * source0.world;
			}
			if (loading) ++loadMeshes;
			if (!(i & 1023)) { LoadTick() iferr_return; }
		}
		if (outer) { FlushPlacements(root, start) iferr_return; }
		return maxon::OK;
	}
	maxon::Result<void> InstanceGeometry(Root& root, InstanceObject *instance, const Matrix& world, const String& path,
		const Inherited& inheritance, UInt64& signature, Bool forceGeometry, Bool layoutOnly)
	{
		iferr_scope;
		BaseObject *source = instance ? const_cast<BaseObject *>(instance->GetReferenceObject(document)) : nullptr;
		if (!source || source == instance) return maxon::OK;
		if (instanceDepth >= 16)
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Instance recursion exceeds 16 levels."_s);
		++instanceDepth;
		finally { --instanceDepth; };
		const Matrix sourceLocal = ~source->GetMl(); // CacheTree applies the source Ml again.
		if (instance->IsMultiInstance())
		{
			// GetInstanceMatrix is global; delta adapts a reference reached through another instance.
			const Matrix placement = world * ~instance->GetMg();
			if (!offline && !root.perPlacement)
				return MultiInstance(root, source, instance, placement, sourceLocal, path, inheritance, signature, forceGeometry, layoutOnly);
			const UInt count = instance->GetInstanceCount();
			if (Int(count) + root.surfaces.GetCount() > kMaxRootSurfaces)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, String("Multi-Instance '") + instance->GetName() +
					String("' has ") + String::UIntToString(UInt64(count)) + String(" instances; the per-object limit is 262144."));
			for (UInt i = 0; i < count; ++i)
				CacheTree(root, source, placement * instance->GetInstanceMatrix(i) * sourceLocal,
					path + String("/instance/") + String::UIntToString(UInt64(i)), inheritance, signature, forceGeometry, layoutOnly, true) iferr_return;
		}
		else
			CacheTree(root, source, world * sourceLocal, path + String("/reference"), inheritance, signature, forceGeometry, layoutOnly, true) iferr_return;
		return maxon::OK;
	}
	maxon::Result<void> CacheTree(Root& root,
																BaseObject *first,
																const Matrix& parent,
																const String& prefix,
																const Inherited& inheritance,
																UInt64& signature,
																Bool forceGeometry,
																Bool layoutOnly = false,
														Bool single = false)
	{
		iferr_scope;
		Int32 index = 0;
		for (BaseObject *object = first; object; object = single ? nullptr : object->GetNext(), ++index)
		{
			Inherited current = inheritance;
			if (object->GetRenderMode() != MODE_UNDEF) current.visible = object->GetRenderMode() == MODE_ON;
			const LayerData *layer = object->GetLayerData(document);
			current.layerExcluded = current.layerExcluded || (layer && !layer->render);
			current.objectProperties = ResolveObjectSettings(object, inheritance.objectProperties);
			current.excluded = current.layerExcluded || current.objectProperties.excluded;
			const String path = prefix + String("/") + String::IntToString(index);
			const Matrix world = parent * object->GetMl();
			if (!layoutOnly && !motionOnly && object->GetTag(Ttexture))
			{
				// The last visit is the one on the current path, also below instances.
				if (Matrix *known = cacheWorld.FindValue(object)) *known = world;
				else { cacheWorld.Insert(object, world) iferr_return; }
			}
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
									current,
									signature,
									forceGeometry,
									layoutOnly) iferr_return;
			}
			else { if (IsSceneLight(object) && !object->GetBit(BIT_CONTROLOBJECT))
			{
				if (!layoutOnly && !root.moDataLights && instanceDepth == 0)
					{ GeneratedLightNode(root, object, world, path, current) iferr_return; }
			}
			else { if (object->IsInstanceOf(Oinstance))
			{
				if (!layoutOnly && !root.moDataLights && instanceDepth == 0)
					{ LightReference(root, object, world, path, current, 0, false) iferr_return; }
				InstanceGeometry(root, static_cast<InstanceObject *>(object), world, path, current, signature, forceGeometry, layoutOnly) iferr_return;
			}
			else { if (object->IsInstanceOf(Opolygon) && !object->GetBit(BIT_CONTROLOBJECT))
			{
				// IDs belong to evaluated polygon paths. A service wrapper's type
				// can change without changing any renderer entity.
				signature = (signature ^ UInt64(type)) * 1099511628211ull;
				signature = (signature ^ UInt64(path.GetHashCode())) * 1099511628211ull;
				if (loading && !motionOnly)
				{
					if (layoutOnly) ++loadTotal;
					else { ++loadDone; ++loadMeshes; }
					LoadTick() iferr_return;
				}
				if (!layoutOnly)
					{ SurfaceNode(root, static_cast<PolygonObject *>(object), world, path, current, forceGeometry)
						iferr_return; }
			} } } }
			if (object->GetDown())
				{ CacheTree(root,
									object->GetDown(),
									world,
									path + String("/child"),
									current,
									signature,
									forceGeometry,
									layoutOnly) iferr_return; }
		}
		return maxon::OK;
	}
    void AuditLightReader(BaseObject *light,UInt64 id,LightState& state)
    {
        if(referenceOnly || motionOnly || !::cinecycles::CaptureContext())return;
        if(light->IsInstanceOf(Orssky))return; // no native/RS light parameters; light.translation reports it
        const Bool rs=light->IsInstanceOf(Orslight);
        const Int32 nativeIds[]={LIGHT_TYPE,LIGHT_COLOR,LIGHT_BRIGHTNESS,LIGHT_AREADETAILS_SHAPE,LIGHT_AREADETAILS_SIZEX,LIGHT_AREADETAILS_SIZEY};
        Int32 rsIds[]={REDSHIFT_LIGHT_TYPE,REDSHIFT_LIGHT_PHYSICAL_COLOR,REDSHIFT_LIGHT_PHYSICAL_INTENSITY,REDSHIFT_LIGHT_PHYSICAL_EXPOSURE,REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE,REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY};
        GeData typeValue;
        if(rs && light->GetParameter(CreateDescID(DescLevel(REDSHIFT_LIGHT_TYPE)),typeValue,DESCFLAGS_GET::NONE) && typeValue.GetType()==DA_LONG)
        {
            const Int32 kind=typeValue.GetInt32();
            if(kind==REDSHIFT_LIGHT_TYPE_DOME){rsIds[1]=REDSHIFT_LIGHT_DOME_COLOR;rsIds[2]=REDSHIFT_LIGHT_DOME_MULTIPLIER;rsIds[3]=REDSHIFT_LIGHT_DOME_EXPOSURE0;rsIds[4]=REDSHIFT_LIGHT_DOME_ENVTYPE;rsIds[5]=REDSHIFT_LIGHT_DOME_FLIP_HORIZONTAL;}
            else if(kind==REDSHIFT_LIGHT_TYPE_IES){rsIds[1]=REDSHIFT_LIGHT_IES_COLOR;rsIds[2]=REDSHIFT_LIGHT_IES_MULTIPLIER;rsIds[3]=REDSHIFT_LIGHT_IES_EXPOSURE;rsIds[4]=REDSHIFT_LIGHT_IES_COLORMODE;rsIds[5]=REDSHIFT_LIGHT_IES_TEMPERATURE;}
            else if(kind==REDSHIFT_LIGHT_TYPE_PORTAL){rsIds[1]=REDSHIFT_LIGHT_PORTAL_TINT_COLOR;rsIds[2]=REDSHIFT_LIGHT_PORTAL_MULTIPLIER;rsIds[3]=REDSHIFT_LIGHT_PORTAL_EXPOSURE;rsIds[4]=REDSHIFT_LIGHT_PORTAL_SIZEX;rsIds[5]=REDSHIFT_LIGHT_PORTAL_SIZEY;}
            else if(kind==REDSHIFT_LIGHT_TYPE_PHYSICALSUN){rsIds[1]=REDSHIFT_LIGHT_PHYSICALSUN_TINT;rsIds[2]=REDSHIFT_LIGHT_PHYSICALSUN_MULTIPLIER;rsIds[3]=REDSHIFT_LIGHT_PHYSICALSUN_SUN_DISK_SCALE;rsIds[4]=REDSHIFT_LIGHT_PHYSICALSUN_MODEL;rsIds[5]=REDSHIFT_LIGHT_PHYSICALSUN_HAZE;}
        }
        String message=String("object_type=")+String::IntToString(light->GetType())+String(" family=")+String(rs?"RS":"C4D");
        Bool unknown=false;
        for(Int32 i=0;i<6;++i)
        {
            const Int32 parameter=rs?rsIds[i]:nativeIds[i];GeData value;
            const Bool read=light->GetParameter(CreateDescID(DescLevel(parameter)),value,DESCFLAGS_GET::NONE);
            const Int32 type=read?value.GetType():DA_NIL;
            message+=String(" | parameter[")+String::IntToString(parameter)+String("] datatype=")+String::IntToString(type)+String(" source=");
            if(type==DA_LONG)message+=String::IntToString(value.GetInt32());
            else if(type==DA_LLONG){message+=String::IntToString(value.GetInt64())+String(" (typed Int64)");}
            else if(type==DA_REAL)message+=String::FloatToString(value.GetFloat());
            else if(type==DA_VECTOR){const auto v=value.GetVector();message+=String("(")+String::FloatToString(v.x)+String(",")+String::FloatToString(v.y)+String(",")+String::FloatToString(v.z)+String(")");}
            else {message+=String("unreadable/unsupported; no diagnostic fallback substituted");unknown=true;}
        }
        if(rs)
        {
            // Texture field: which public read path (if any) yields the file name.
            const Bool dome=LightInteger(*light,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_DOME;
            String trace;
            const String file=LightFileParameter(light,dome?REDSHIFT_LIGHT_DOME_TEX0:REDSHIFT_LIGHT_PHYSICAL_TEXTURE,&trace);
            message+=String(" | texture ")+trace+(file.IsEmpty()?String(" => no path"):String());
        }
        if(message==state.readerAudit)return;state.readerAudit=message;
        FeedbackContext c;c.document=document->GetDocumentName().GetString();c.epoch=mailbox?mailbox->Epoch():(offline?1:0);c.entity=id;
        c.path=light->GetName();BaseObject *parent=AssignmentParent(light);
        for(Int depth=0;parent && depth<64;++depth,parent=AssignmentParent(parent))c.path=parent->GetName()+String("/")+c.path;
        c.parameter=rs?REDSHIFT_LIGHT_TYPE:LIGHT_TYPE;
        Feedback(unknown?FeedbackLevel::Warning:FeedbackLevel::Info,"light.reader"_s,message+String(" | public parameter inventory; shared native/RS light reader"),c);
    }
	void ResolveLightWarning(LightState& state)
	{
		if (!state.skipped) return;
		if (!referenceOnly && ::cinecycles::CaptureContext())
			FeedbackResolved("light.unsupported"_s, state.context);
        state.skipped=false;state.reason=String();
	}
 void RetireLightResources(LightState& state)
 {
  if(state.pending){state.pending=false;--stats.pendingImages;}
  if(!referenceOnly && state.resources.entity && ::cinecycles::CaptureContext())
  {
   FeedbackResolved("light.loading"_s,state.resources);FeedbackResolved("light.approximation"_s,state.resources);FeedbackResolved("light.resource"_s,state.resources);
  }
  state.warningAudit=String();state.resourceAudit=String();state.resources=FeedbackContext();
  state.paths.Reset();state.image=String();state.ies=String();state.haveLight=false;state.captured=PointLight();
 }
	maxon::Result<void> SkipUnsupportedLight(BaseObject *light, UInt64 id, LightState& state,
		const Exporter& exporter, Bool *on)
	{
		iferr_scope;
		if (on) *on = false;
        RetireLightResources(state);
		if (!state.skipped) { Word(delta::Light, id, 0, 0) iferr_return; }
		if (!state.skipped || state.reason != exporter.error)
		{
			ResolveLightWarning(state);
			state.reason = exporter.error;
            state.context=FeedbackContext();
			state.context.document = document->GetDocumentName().GetString();
			state.context.epoch = mailbox ? mailbox->Epoch() : 0;
			state.context.entity = id;
			state.context.parameter = exporter.unsupportedLightParameter;
			// Include the source generator above an evaluated Light cache node.
			BaseObject *part = light;
			for (Int depth = 0; part && depth < 64; ++depth, part = AssignmentParent(part))
				state.context.path = part->GetName() + (state.context.path.IsEmpty() ? String() : String("/") + state.context.path);
			if (!referenceOnly)
				Feedback(FeedbackLevel::Warning, "light.unsupported"_s,
					String("Skipped light: ") + state.reason + String(". Remaining scene continues."), state.context);
		}
		state.skipped = true;
		return maxon::OK;
	}
#include "scene_light_resources.inc"
	maxon::Result<void> LightFields(BaseObject *light, UInt64 id, LightState& lightState, const Inherited& inheritance,
		const Matrix *world = nullptr, Bool *on = nullptr, UChar *previous = nullptr, Bool recordInitialized = false)
	{
		iferr_scope_handler
		{
			CaptureFailure("light capture"_s, String(err.ToString()), light, id);
			return err;
		};
		// Capability transitions and Feedback wait for the safe data observer.
		// Draw keeps the last known light and never reads names for warnings.
		if(motionOnly && (lightState.skipped || lightState.pending))return maxon::OK;
        DiagnosticEntity(id,light);
        AuditLightReader(light,id,lightState);
        PointLight value;
        if(motionOnly)
        {
            if(!lightState.haveLight)return maxon::OK;
            // Draw only moves the last complete description. In particular it
            // cannot lose a Sky material tint or re-enable an unresolved IES.
            value=lightState.captured;
            const Matrix matrix=world?*world:light->GetMg();
            const Float sx=matrix.sqmat.v1.GetLength(),sy=matrix.sqmat.v2.GetLength(),sz=matrix.sqmat.v3.GetLength();
            if(!(sx>1e-12 && sy>1e-12 && sz>1e-12))return maxon::OK;
            value.position=value.type==5?Vector(0):matrix.off*kScale;value.u=matrix.sqmat.v1/sx;
            value.v=matrix.sqmat.v2/sy;value.normal=matrix.sqmat.v3/sz;
            // RS Sun & Sky in Viewport Widget mode: rotating the object moves the sun.
            if(value.sky && value.skyFollowsObject)
            {
                const Vector sun=-value.normal;
                if(sun.GetLength()>1e-6 && !(sun.GetNormalized()==lightState.captured.skySun))
                {
                    value.skySun=sun.GetNormalized();lightState.captured.skySun=value.skySun;
                    SkyField(id,value) iferr_return;
                }
            }
        }
        else
        {
            Exporter exporter;
            exporter.document=document;exporter.ocio=ocio;exporter.renderInit.Init(document);
            exporter.readonly=true;exporter.includeHidden=true;
            Inherited state=inheritance;
            if(!exporter.Do(&state,light,world?*world:light->GetMg(),false) || exporter.lights.GetCount()!=1)
            {
                if(exporter.unsupportedLight)return SkipUnsupportedLight(light,id,lightState,exporter,on);
                error=exporter.error.IsPopulated()?exporter.error:String("Light is not supported by Cycles.");
                return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
            }
            if(lightState.skipped || !lightState.haveLight)recordInitialized=false;
            value=exporter.lights[0];
            Bool pending=false;ExtendedLightFields(id,value,lightState,pending) iferr_return;
            if(pending)return maxon::OK;
            lightState.captured=value;lightState.haveLight=true;
        }
		BaseTag *settings=FindRenderTag(light,kCinecyclesLightTagId);
        // The object enable switch always wins: Override may only switch an enabled light off.
        const Bool emitting=light->GetDeformMode() && (TagOverrides(settings,CC_LIGHT_OVERRIDE_VISIBILITY)?
            settings->GetDataInstanceRef().GetBool(CC_LIGHT_EMISSION_ENABLED,true):
            (light->IsInstanceOf(Orslight)||light->IsInstanceOf(Osky)||light->IsInstanceOf(Orssky)||!lux::Integer(*light,LIGHT_NOLIGHTRADIATION)));
        const Bool enabled = inheritance.visible && !inheritance.excluded && emitting;
		if (on) *on = enabled;
		if (!enabled) value.strength = Vector(0);
        if(!referenceOnly && !motionOnly && ::cinecycles::CaptureContext())
        {
            const String actual=String("translated type=")+String::IntToString(Int32(value.type))+
                String(" strength=(")+String::FloatToString(value.strength.x)+String(",")+String::FloatToString(value.strength.y)+String(",")+String::FloatToString(value.strength.z)+
                String(") radius_m=")+String::FloatToString(value.radius)+String(" size_m=(")+String::FloatToString(value.sizeU)+String(",")+String::FloatToString(value.sizeV)+
                String(") spread_rad=")+String::FloatToString(value.spread)+String(" cone_rad=")+String::FloatToString(value.angle)+
                String(" blend=")+String::FloatToString(value.blend)+String(" sun_rad=")+String::FloatToString(value.sunAngle)+
                String(" flags=")+String::IntToString(Int64(value.flags))+String(" bounces=")+String::IntToString(Int64(value.bounces))+
                String(" enabled=")+String::IntToString(enabled?1:0);
            if(actual!=lightState.translationAudit)
            {
                lightState.translationAudit=actual;FeedbackContext c;c.document=document->GetDocumentName().GetString();
                c.epoch=mailbox?mailbox->Epoch():(offline?1:0);c.entity=id;c.path=light->GetName();
                Feedback(FeedbackLevel::Info,"light.translation"_s,actual,c);
            }
        }
		UChar record[84];
		WriteLight(record, value);
		if (!recordInitialized) { Word(delta::Light, id, 0, 1) iferr_return; }
		const Int32 offsets[11] = { 0, 12, 24, 28, 32, 44, 56, 68, 72, 76, 80 };
		for (UInt32 i = 0; i < 11; ++i)
		{
			const UInt32 size = delta::ScalarSize(delta::Light, i + 1);
			if (!recordInitialized || !previous || memcmp(previous + offsets[i], record + offsets[i], size) != 0)
				{ Add({ id, delta::Light, i + 1 }, record + offsets[i], size) iferr_return; }
		}
		if (previous) CopyMem(record, previous, sizeof(record));
		if (!motionOnly)
		{
			// Light Group: the Cyclex Light tag name, else the nearest Cyclex Object tag override.
			String groupName = settings ? settings->GetDataInstanceRef().GetString(CC_LIGHT_LIGHT_GROUP) : String();
			if (!groupName.IsPopulated()) groupName = ResolveLightGroupName(light);
			const UInt32 group = LightGroupHash(groupName);
			if (!recordInitialized || !lightState.haveLightGroup || lightState.lightGroup != group)
			{
				Word(delta::Light, id, extra::kLightField, group) iferr_return;
				lightState.lightGroup = group; lightState.haveLightGroup = true;
			}
		}
		ResolveLightWarning(lightState);
		return maxon::OK;
	}
	// ---- Light linking: the light's Project tab (Mode Include/Exclude + Objects), Cinema and Redshift lights.
	// Every light with a non-empty list gets one bit (at most 64). A geometry root's signature is the set of
	// linked lights that do not illuminate it; each distinct signature is one Cycles receiver set (0 = lit by
	// all, at most 63 more). A light's membership mask clears the sets whose signature contains it.
	// Translated: the Illumination column and the hierarchy switch. Not translated: Specularity and Shadow
	// columns, particles/curves/volumes as receivers, Dome/World lights (they reach everything).
	UInt64 linkStamp = 0;
	String linkWarning;
	maxon::Result<void> LinkField(Surface& surface, UInt64 link)
	{
		iferr_scope;
		UChar bytes[8]{};
		Put32(bytes, UInt32(link & 0xffffffffu));
		Put32(bytes + 4, UInt32(link >> 32));
		Add({ surface.id, delta::Object, delta::kLinkObjectField }, bytes, 8) iferr_return;
		surface.linkSent = link;
		return maxon::OK;
	}
	maxon::Result<void> MarkLinked(BaseObject *object, Bool hierarchy, UInt64 bit, maxon::BaseArray<UInt64>& listed, Int depth)
	{
		iferr_scope;
		if (!object || depth > 256)
			return maxon::OK;
		if (const Int *index = rootLookup.FindValue(object))
			if (*index >= 0 && *index < listed.GetCount())
				listed[*index] |= bit;
		if (hierarchy)
			for (BaseObject *child = object->GetDown(); child; child = child->GetNext())
				{ MarkLinked(child, true, bit, listed, depth + 1) iferr_return; }
		return maxon::OK;
	}
	maxon::Result<void> LinkingPass()
	{
		iferr_scope;
		if (!document)
			return maxon::OK;
		const Int count = roots.GetCount();
		// Inputs: every light's data and the object hierarchy; unchanged inputs keep the queued sets.
		UInt64 stamp = (UInt64(document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY)) ^ (UInt64(count) << 32)) * 1099511628211ull;
		for (Int index : lightRoots)
			if (index < count && roots[index].active && roots[index].link)
				if (const BaseList2D *light = roots[index].link->GetLink(document))
					stamp = (stamp ^ UInt64(light->GetDirty(DIRTYFLAGS::DATA)) ^ (UInt64(index) << 40)) * 1099511628211ull;
		if (stamp == linkStamp)
			return maxon::OK;
		linkStamp = stamp;
		maxon::BaseArray<UInt64> listed;
		listed.Resize(count) iferr_return;
		for (Int i = 0; i < count; ++i)
			listed[i] = 0;
		Int lightOf[64]{};
		Int bits = 0;
		UInt64 linked = 0, include = 0;
		Bool tooManyLights = false;
		for (Int index : lightRoots)
		{
			if (index >= count || !roots[index].active || !roots[index].link)
				continue;
			BaseObject *light = static_cast<BaseObject *>(roots[index].link->GetLink(document));
			if (!light)
				continue;
			const Bool redshift = light->IsInstanceOf(Orslight);
			if (!redshift && !light->IsInstanceOf(Olight))
				continue;
			GeData mode, data;
			const Int32 modeId = redshift ? Int32(REDSHIFT_LIGHT_EXCLUSION_MODE) : Int32(LIGHT_EXCLUSION_MODE);
			const Int32 listId = redshift ? Int32(REDSHIFT_LIGHT_EXCLUSION_LIST) : Int32(LIGHT_EXCLUSION_LIST);
			if (!light->GetParameter(CreateDescID(DescLevel(modeId)), mode, DESCFLAGS_GET::NONE) ||
					!light->GetParameter(CreateDescID(DescLevel(listId)), data, DESCFLAGS_GET::NONE) ||
					data.GetType() != CUSTOMDATATYPE_INEXCLUDE_LIST)
				continue;
			const InExcludeData *list = data.GetCustomDataType<InExcludeData>();
			if (!list || list->GetObjectCount() <= 0)
				continue; // An empty list: the light reaches every object.
			if (bits >= 64)
			{
				tooManyLights = true;
				continue;
			}
			const UInt64 bit = UInt64(1) << bits;
			lightOf[bits++] = index;
			linked |= bit;
			if (mode.GetInt32() == (redshift ? Int32(REDSHIFT_LIGHT_EXCLUSION_MODE_INCLUDE) : Int32(LIGHT_EXCLUSION_MODE_INCLUDE)))
				include |= bit;
			// Columns: Cinema light = Illumination, Specularity, Shadows, Hierarchy; Redshift light = Light,
			// Shadow, Hierarchy. Flag bit i = column i switched on.
			const Int32 hierarchyFlag = redshift ? 4 : 8;
			for (Int32 i = 0; i < list->GetObjectCount(); ++i)
			{
				const Int32 flags = list->GetFlags(i);
				if (!(flags & 1))
					continue; // Illumination column off: the entry does not change what the light illuminates.
				BaseList2D *entry = list->ObjectFromIndex(document, i);
				if (entry && entry->IsInstanceOf(Obase))
					{ MarkLinked(static_cast<BaseObject *>(entry), (flags & hierarchyFlag) != 0, bit, listed, 0) iferr_return; }
			}
		}
		UInt64 signatures[64]{};
		Int sets = 1;
		Bool tooManySets = false;
		for (Int r = 0; r < count; ++r)
		{
			Root& root = roots[r];
			UInt32 set = 0;
			if (linked && root.active && !root.light)
			{
				// Exclude mode: a listed root is not lit. Include mode: only listed roots are lit.
				const UInt64 notLit = ((listed[r] & ~include) | (~listed[r] & include)) & linked;
				if (notLit)
				{
					Int s = 1;
					while (s < sets && signatures[s] != notLit)
						++s;
					if (s == sets)
					{
						if (sets < 64) signatures[sets++] = notLit;
						else { tooManySets = true; s = 0; }
					}
					set = UInt32(s);
				}
			}
			if (set != root.receiverSet)
			{
				root.receiverSet = set;
				for (Surface& surface : root.surfaces)
					if (surface.initialized && surface.objectPublished && surface.linkSent != UInt64(set))
						{ LinkField(surface, UInt64(set)) iferr_return; }
			}
		}
		for (Int index : lightRoots)
		{
			if (index >= count)
				continue;
			Root& root = roots[index];
			UInt64 mask = ~UInt64(0);
			for (Int l = 0; l < bits; ++l)
				if (lightOf[l] == index)
					for (Int s = 1; s < sets; ++s)
						if (signatures[s] & (UInt64(1) << l))
							mask &= ~(UInt64(1) << s);
			if (mask != root.lightMembership)
			{
				UChar bytes[16]{};
				delta::W64(bytes, mask);
				delta::W64(bytes + 8, ~UInt64(0)); // Shadow linking is not translated: every set blocks.
				Add({ root.id, delta::Light, delta::kLinkLightField }, bytes, 16) iferr_return;
				root.lightMembership = mask;
			}
		}
		const String warning = tooManyLights ? "More than 64 lights use Include/Exclude; the others light every object."_s :
			(tooManySets ? "Include/Exclude needs more than 63 different object groups; the rest are lit by every light."_s : String());
		if (!referenceOnly && warning != linkWarning)
		{
			FeedbackContext context;
			context.document = document->GetDocumentName().GetString();
			context.epoch = mailbox ? mailbox->Epoch() : (offline ? 1 : 0);
			if (warning.IsPopulated()) Feedback(FeedbackLevel::Warning, "light.linking"_s, warning, context);
			else FeedbackResolved("light.linking"_s, context);
			linkWarning = warning;
		}
		return maxon::OK;
	}
	maxon::Result<void> QueueRecent(Root& root, UInt64 now)
	{
		iferr_scope;
		root.lastChange = now;
		if (!root.recentQueued)
		{
			recentRoots.Append(root.index) iferr_return;
			root.recentQueued = true;
		}
		return maxon::OK;
	}
	void WaitingCache(Root& root, Bool waiting)
	{
		if (root.waitingCache == waiting) return;
		root.waitingCache = waiting;
		if (waiting) ++stats.pendingGeometry;
		else --stats.pendingGeometry;
	}
	maxon::Result<void> RetireSurfaces(Root& root)
	{
		iferr_scope;
		// One publication includes tombstones and all new meshes. No partial
		// worker scene and no guessed identity when generated paths change.
		for (const auto& surface : root.surfaces)
			{ Word(delta::Object, surface.id, 0, 0) iferr_return; }
		for (auto& surface : root.surfaces)
			for (auto& binding : surface.assignments)
			{
				BaseLink::Free(binding.tag);
				BaseLink::Free(binding.owner);
			}
		stats.retiredSurfaces += UInt64(root.surfaces.GetCount());
		root.surfaces.Reset();
		root.surfaceLookup.Reset();
		root.surfaceCursor = 0;
		root.largeStamp = 0;
		root.placed = 0;
		root.contentOwners.Reset();
		root.prototypes.Reset();
		return maxon::OK;
	}
	#include "scene_curves.inc"
	#include "scene_volumes.inc"
	#include "scene_motion_capture.inc"
	maxon::Result<void> CheckRoot(Root& root)
	{
		BaseObject *object = static_cast<BaseObject *>(root.link->GetLink(document));
		iferr_scope_handler
		{
			if (loadFailure.IsEmpty())
				CaptureFailure("object update"_s, String(err.ToString()), object, root.id);
			return err;
		};
		if (!object || !root.active)
			return maxon::OK;
		const UInt64 dataStamp = DataStamp(object);
		// Recovery audit also notices assignment edits which did not propagate a
		// coarse dirty stamp. SurfaceNode still skips unchanged vertices/normals.
		Bool lightPending=root.lightState.pending;
        for(const auto& generated:root.generatedLights)lightPending=lightPending||generated.lightState.pending;
        if (!forceDataCapture && !lightPending && root.initialized && !root.waitingCache && dataStamp == root.dataStamp && object->GetType() != Ofpgroup &&
			GetTickCount64() - root.lastDataCheck < Max(auditMs, Min(root.dataCostUs / 50, UInt64(15000))))
		{
			root.lastCheck = GetTickCount64();
			++stats.checked;
			return MotionRoot(root, root.lastCheck, true);
		}
		if (!object->IsInstanceOf(Ocamera) && !object->IsInstanceOf(Ostage) && !IsSceneLight(object))
			{ SceneReadBarrier() iferr_return; }
		const UInt64 visitStarted = cinecycles::platform::NowMicroseconds();
		if (loading) { loadName = object->GetName(); loadDone = loadTotal = 0; }
		visitedRoot = object;
		cacheWorld.Reset(); // Pointers are valid for one visit only.
		WarnCompositing(object) iferr_return;
		WarnMoInstance(object, root.id) iferr_return;
		const UInt64 tagStamp = Tags(object);
		const UInt32 data = object->GetDirty(DIRTYFLAGS::DATA);
		const UInt32 cacheDirty = object->GetDirty(DIRTYFLAGS::CACHE);
		Bool forceGeometry = !root.initialized || tagStamp != root.tags || data != root.dirty;
		const Inherited inheritance = Inheritance(object);
		BeginGeneratedLights(root);
		root.moDataLights = ConsumedLightSource(object) ||
			(!object->GetDeformMode() && (object->IsInstanceOf(Omgcloner) ||
			 object->IsInstanceOf(Osymmetry) || object->IsInstanceOf(Osymmetrygenerator)));
		if (!root.moDataLights && object->IsInstanceOf(Omgcloner) && object->GetDeformMode())
			{ ClonerLights(root, object, object->GetMg(), "modata"_s, inheritance, root.moDataLights) iferr_return; }
		const UInt64 now = GetTickCount64();
		root.lastCheck = now;
		++stats.checked;
        if(!CurveSource(object) && root.curveOn){RetireCurve(root) iferr_return;}
        if(!VolumeSource(object) && (root.volumeOn || root.volumeWarning.IsPopulated())){RetireVolume(root) iferr_return;}
        if(VolumeSource(object)) {
            // V2: Volume Builder/Loader/Filter/Pyro grids; no polygon cache is owed.
            WaitingCache(root,false);
            if(!root.surfaces.IsEmpty()){RetireSurfaces(root) iferr_return;}
            if(root.curveOn){RetireCurve(root) iferr_return;}
            VolumeFields(root,object,inheritance,forceGeometry) iferr_return;
        }
        else if(CurveSource(object)) {
            WaitingCache(root,false);
            if(!root.surfaces.IsEmpty()){RetireSurfaces(root) iferr_return;}
            // A disabled generator (green check off) renders nothing; CurveFields publishes it again when enabled.
            if(!object->GetDeformMode() && ((object->GetInfo()&OBJECT_GENERATOR)||object->IsInstanceOf(Ohair)||object->IsInstanceOf(Ofur)))
                { if(root.curveOn || root.curveWarning.IsPopulated()){RetireCurve(root) iferr_return;} }
            else { CurveFields(root,object,inheritance,forceGeometry) iferr_return; }
        }
        else if (object->GetType() == Ofpgroup)
        {
            WaitingCache(root,false);
            if (!root.surfaces.IsEmpty()) { RetireSurfaces(root) iferr_return; }
            ParticleFields(root,object,inheritance) iferr_return;
        }
        else if (IsSceneLight(object))
        {
            if (ConsumedLightSource(object))
			{
				Word(delta::Light, root.id, 0, 0) iferr_return;
				root.lightOn = false;
				ResolveLightWarning(root.lightState);RetireLightResources(root.lightState);
			}
			else { LightFields(object, root.id, root.lightState, inheritance, nullptr, &root.lightOn) iferr_return; }
		}
		else { if (root.moDataLights && object->IsInstanceOf(Omgcloner) && LightOnlySourceTree(object->GetDown()))
		{
			// A light-only MoData result is complete even if Cinema deliberately
			// omits a geometry cache for render-/multi-instanced lights.
			if (!root.surfaces.IsEmpty()) { RetireSurfaces(root) iferr_return; }
			WaitingCache(root, false);
			root.missingCacheSince = 0;
			root.layoutKind = 0;
			root.signature = 14695981039346656037ull;
		}
		else { if (!object->IsInstanceOf(Ocamera) && !object->IsInstanceOf(Ostage))
		{
			constexpr UInt64 emptySignature = 14695981039346656037ull;
			UInt64 signature = emptySignature;
			BaseObject *cache = object->GetDeformCache();
			const Bool deform = cache != nullptr;
			if (!cache) cache = object->GetCache();
			// A rebuilt cache can reuse both the old address and its initial
			// local dirty counters. The owner's CACHE stamp closes that hole.
			if (cache && root.initialized && cacheDirty != root.cacheDirty) forceGeometry = true;
			const Bool polygon = object->IsInstanceOf(Opolygon) && !object->GetBit(BIT_CONTROLOBJECT);
			const Bool generator = (object->GetInfo() & OBJECT_GENERATOR) != 0;
			const Bool wasCached = root.layoutKind == 2 || root.layoutKind == 3;
            // Render copies also contain consumed generator inputs, spline
            // profiles and disabled/hidden generators. They owe no mesh cache.
            const Bool needsFinalGeometry = inheritance.visible && !inheritance.excluded &&
                !object->GetBit(BIT_CONTROLOBJECT) && object->GetDeformMode() &&
                !(object->GetInfo() & OBJECT_ISSPLINE);
			if (!cache && (wasCached || (!polygon && generator)) && (!offline || needsFinalGeometry))
			{
				// A temporarily absent evaluated cache is not desynchronization.
				// Keep the previous result briefly, then remove just this result.
				// Never execute/evaluate the document from a viewport Draw hook.
				WaitingCache(root, true);
				QueueRecent(root, now) iferr_return;
				if (!root.missingCacheSince) root.missingCacheSince = now;
				if (root.moDataLights) { FinishGeneratedLights(root, object) iferr_return; }
				// Final: Cinema evaluated the render copy before the video post and
				// nothing re-executes it between capture slices, so a cache still
				// absent after the grace never arrives (e.g. an empty Connect).
				if (now - root.missingCacheSince < (offline ? 1000u : 250u)) return maxon::OK;
				if (offline)
				{
					if (!referenceOnly)
					{
						FeedbackContext context;
						context.document = document->GetDocumentName().GetString();
						context.epoch = 1; context.entity = root.id; context.path = object->GetName();
						Feedback(FeedbackLevel::Warning, "render.empty_generator"_s,
							"Generator has no evaluated geometry in the render document (empty input?); it is rendered as empty."_s, context);
					}
				}
				else if (!polygon && generator)
				{
					if (!root.surfaces.IsEmpty())
					{
						RetireSurfaces(root) iferr_return;
						++stats.cacheRebuilds;
					}
					if (!root.moDataLights) { RetireGeneratedLights(root, true) iferr_return; }
					root.layoutKind = 0; root.signature = emptySignature;
					return maxon::OK; // Poll again: a valid cache can arrive later.
				}
				// A native polygon with its deformer removed may now be the valid
				// source itself. Other non-generators can legitimately become empty.
			}
			WaitingCache(root, false);
			root.missingCacheSince = 0;
			const UInt32 layoutKind = cache ? (deform ? 3u : 2u) : (polygon ? 1u : 0u);
			if (cache)
				{ CacheTree(root, cache, object->GetMg(), String(deform ? "d" : "c"),
					inheritance, signature, forceGeometry, true) iferr_return; }
			if (root.initialized && (root.signature != signature || root.layoutKind != layoutKind))
			{
				// Reconcile only this generator/root. New paths have new IDs;
				// unaffected roots, materials, camera and the worker session survive.
				RetireSurfaces(root) iferr_return;
				++stats.cacheRebuilds;
				forceGeometry = true;
			}
			if (cache)
			{
				signature = emptySignature;
				CacheTree(root, cache, object->GetMg(), String(deform ? "d" : "c"),
					inheritance, signature, forceGeometry) iferr_return;
			}
			else { if (polygon)
				{ SurfaceNode(root, static_cast<PolygonObject *>(object), object->GetMg(),
					"source"_s, inheritance, forceGeometry) iferr_return; }
                }
			root.signature = signature;
			root.layoutKind = layoutKind;
		} } }
		FinishGeneratedLights(root, object) iferr_return;
		if (forceGeometry)
			root.lastChange = now;
		if (now - root.lastChange < 1000 && !root.recentQueued)
		{
			recentRoots.Append(root.index) iferr_return;
			root.recentQueued = true;
		}
		root.lastDataCheck = GetTickCount64(); // After the visit: a slow one must not be due again at once.
		root.dataCostUs = cinecycles::platform::NowMicroseconds() - visitStarted;
		root.dataStamp = DataStamp(object);
		root.tags = tagStamp;
		root.dirty = data;
		root.cacheDirty = cacheDirty;
		root.initialized = true;
		root.category = (object->IsInstanceOf(Ocamera) || object->IsInstanceOf(Ostage) || IsSceneLight(object))
			? UChar(0)
			: ((object->GetType() == Ofpgroup || object->IsInstanceOf(Omgcloner)) ? UChar(2) : UChar(1));
		return maxon::OK;
	}
	maxon::Result<void> CheckAncestors(BaseObject *object, UInt64 now)
	{
		iferr_scope;
		// Editing a selected deformer/spline/child changes a parent's evaluated
		// mesh. Prioritize that owner too; do not wait for the background sweep.
		for (auto *parent = object ? object->GetUp() : nullptr; parent; parent = parent->GetUp())
			{ if (Int *index = rootLookup.FindValue(parent))
				{ if (roots[*index].active && now - roots[*index].lastCheck >= 80 && !Deferred(roots[*index]))
					{ CheckRoot(roots[*index]) iferr_return; } } }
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
				root.dynamic = object->GetFirstCTrack() != nullptr || VolumeSource(object) || (CurveSource(object) && (!(object->GetInfo() & OBJECT_ISSPLINE) || object->IsInstanceOf(Ohair)));
				root.light = IsSceneLight(object);
				for (BaseTag *tag = object->GetFirstTag(); tag; tag = tag->GetNext())
					root.dynamic = root.dynamic || (tag->GetInfo() & TAG_EXPRESSION) != 0;
				rootLookup.Insert(object, index) iferr_return;
				if (root.dynamic)
					{ dynamicRoots.Append(index) iferr_return; }
				if (root.light)
					{ lightRoots.Append(index) iferr_return; }
			}
            if(object->IsInstanceOf(Orslight))AuditLightReader(object,roots[index].id,roots[index].lightState);
			roots[index].seen = true;
			roots[index].active = true;
		}
		for (auto& root : roots)
			{ if (!root.seen && root.active)
			{
                RetireSurfaces(root) iferr_return;
                RetireParticles(root) iferr_return;
                RetireCurve(root) iferr_return;
                RetireVolume(root) iferr_return;
                if (root.particleWarning.IsPopulated() && !referenceOnly)
                    FeedbackResolved("particle.capture"_s,root.particleContext);
                root.particleWarning = String();
                RetireGeneratedLights(root, true) iferr_return;
				WaitingCache(root, false);
				root.missingCacheSince = 0;
				if (root.light)
					{ Word(delta::Light, root.id, 0, 0) iferr_return; }
				ResolveLightWarning(root.lightState);RetireLightResources(root.lightState);
				root.active = false;
			} }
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
			{ const BaseObject *self = static_cast<BaseObject *>(root.link->GetLink(document)); root.dynamic = self && (VolumeSource(self) || (CurveSource(self) && (!(self->GetInfo() & OBJECT_ISSPLINE) || self->IsInstanceOf(Ohair)))); }
			for (BaseObject *parent = static_cast<BaseObject *>(root.link->GetLink(document)); parent;
					 parent = parent->GetUp())
			{
				root.dynamic = root.dynamic || parent->GetFirstCTrack() != nullptr;
				for (BaseTag *tag = parent->GetFirstTag(); tag; tag = tag->GetNext())
					root.dynamic = root.dynamic || (tag->GetInfo() & TAG_EXPRESSION) != 0;
			}
			if (root.dynamic)
				{ dynamicRoots.Append(index) iferr_return; }
		}
		for (BaseMaterial *material = document->GetFirstMaterial(); material; material = material->GetNext())
			if (material->GetType() != Mhair) { MaterialId(material) iferr_return; } // Hair Material is read with its strands.
		// Material deletion is emitted after affected assignment patches are captured.
		lastStructure = GetTickCount64();
		hierarchyDirty = document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::MATERIAL);
		return maxon::OK;
	}
	maxon::Result<void> CameraFields()
	{
		iferr_scope;
		UChar values[kPreviewCameraBytes];
		UInt64 identity = 0;
		String cameraWarning;
		if (!ReadPreviewCameraState(document, width, height, values, identity, finalCamera, &error, &cameraLabel,nullptr,&cameraWarning))
		{
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
  if(!referenceOnly && ::cinecycles::CaptureContext())
  {
   FeedbackContext cameraContext;cameraContext.document=document->GetDocumentName().GetString();cameraContext.epoch=mailbox?mailbox->Epoch():(offline?1:0);cameraContext.entity=1;
   if(cameraWarning.IsPopulated())Feedback(FeedbackLevel::Warning,String("camera.approximation"),cameraLabel+String(" | ")+cameraWarning,cameraContext);
   else FeedbackResolved("camera.approximation"_s,cameraContext);
  }
		if (!initialized || identity != cameraIdentity || memcmp(values, camera, kPreviewCameraBytes) != 0)
		{
   Word(delta::Camera, 1, 0, 1) iferr_return;
			Add({ 1, delta::Camera, 1 }, values, 48) iferr_return;
			Add({ 1, delta::Camera, 2 }, values + 48, 4) iferr_return;
			Add({ 1, delta::Camera, 3 }, values + 52, 4) iferr_return;
			Add({1,delta::Camera,4},values+56,24) iferr_return;
			Add({1,delta::Camera,5},values+80,20) iferr_return;
			Add({1,delta::Camera,6},values+100,8) iferr_return;
			Add({1,delta::Camera,delta::camera_lens::kLensField},values+108,delta::camera_lens::kLensBytes) iferr_return;
			CopyMem(values, camera, kPreviewCameraBytes);
			cameraIdentity = identity;
		}
		// Cyclex "Use Default Light" OFF: no camera light object at all. Present=0 makes the
		// worker delete light id 1, and the light record is not sent. Unreadable settings keep ON.
		render::Settings lightSettings;
		if (ReadDocumentRenderSettings(document, !offline, lightSettings) && !lightSettings.b(render::UseDefaultLight))
		{
			Word(delta::Light, 1, 0, 0) iferr_return;
			return maxon::OK;
		}
		// Preserve the existing camera-following fallback without moving authored lights.
		Bool authored = false;
		for (Int index : lightRoots)
			authored = authored || (roots[index].active && roots[index].lightOn);
		for (Int index : generatedLightRoots)
			authored = authored || (roots[index].active && roots[index].generatedOn);
		PointLight light;
		light.position =
			authored ? Vector(0) : Vector(ReadFloat(values + 12), ReadFloat(values + 28), ReadFloat(values + 44));
		light.strength = Vector(authored ? 0 : 100);
		UChar record[84];
		WriteLight(record, light);
		Word(delta::Light, 1, 0, 1) iferr_return;
		const Int32 offsets[11] = { 0, 12, 24, 28, 32, 44, 56, 68, 72, 76, 80 };
		for (UInt32 i = 0; i < 11; ++i)
			{ Add({ 1, delta::Light, i + 1 }, record + offsets[i], delta::ScalarSize(delta::Light, i + 1))
				iferr_return; }
		return maxon::OK;
	}
 maxon::Result<void> RenderSettingsFields(){
  iferr_scope;render::Settings settings;
  if(!ReadDocumentRenderSettings(document,!offline,settings))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid document Render Settings"_s);
  UChar bytes[render::kBytes];if(!render::Encode(settings,bytes,sizeof(bytes)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
  if(!haveRenderSettings||memcmp(bytes,renderSettingsBytes,sizeof(bytes))){Add({1,delta::Settings,render::kSettingsField},bytes,sizeof(bytes)) iferr_return;CopyMem(bytes,renderSettingsBytes,sizeof(bytes));haveRenderSettings=true;}
  // IPR AOV preview: the worker creates the Cycles passes with the session, so the mask goes out with
  // the first revision and never changes; the RenderView restarts the IPR when the AOV set changes.
  if(!offline&&iprPasses&&!haveIprPasses){UChar mask[8];delta::W32(mask,UInt32(iprPasses&0xffffffffu));delta::W32(mask+4,UInt32(iprPasses>>32));
   Add({1,delta::Settings,render::kIprPassesField},mask,sizeof(mask)) iferr_return;haveIprPasses=true;}
  // IPR region: the worker crops the frame to this window; the camera keeps the full frame.
  if(!offline&&hasIprWindow&&!haveIprWindow){Add({1,delta::Settings,render::kJobField},iprWindow,sizeof(iprWindow)) iferr_return;haveIprWindow=true;}
  // Light Group / Puzzle Matte planes (IPR and local Final): fixed with the session like the AOV mask.
  if(!extra::Empty(extraSpec)&&!haveExtraSpec){UChar spec[16+4*extra::kMaxLightGroups+12*extra::kMaxMattes];const UInt32 n=extra::Bytes(extraSpec);
   if(!extra::Encode(extraSpec,spec,n))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid Light Group / Puzzle Matte pass set"_s);
   Add({1,delta::Settings,extra::kField},spec,n) iferr_return;haveExtraSpec=true;}
  return maxon::OK;
 }
	Bool Poll(Bool full)
	{
		iferr_scope_handler
		{
			if (loadFailure.IsPopulated())
				error = loadFailure;
			else
				CaptureFailure(full ? "initial scene capture"_s : "incremental scene capture"_s, String(err.ToString()));
			return false;
		};
		if (!::cinecycles::CaptureContext() || !document)
			return false;
		BeginLoad();
		finally { EndLoad(); };
		viewsStopped = false;
		forceDataCapture = full;
		finally
		{
			forceDataCapture = false;
			if (viewsStopped)
				EventAdd(EVENT::FORCEREDRAW | EVENT::NO_PREPARE_SCENE | EVENT::NO_MANAGER_UPDATES);
		};
		RenderSettingsFields() iferr_return;
		if (!Flush())
			return false;
		if (!referenceOnly && !offline && !updates.IsEmpty())
			return true;
		const UInt64 now = GetTickCount64();
		++stats.polls;
		if (full || now - lastStructure >= auditMs ||
				hierarchyDirty != document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::MATERIAL))
			{ Structure() iferr_return; }
		CameraFields() iferr_return;
		const UInt32 documentStamp = document->GetHDirty(
			HDIRTYFLAGS::OBJECT | HDIRTYFLAGS::OBJECT_MATRIX | HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::TAG |
			HDIRTYFLAGS::MATERIAL | HDIRTYFLAGS::SHADER | HDIRTYFLAGS::ANIMATION | HDIRTYFLAGS::NBITS);
		const BaseTime time = document->GetTime();
		// Editor camera remains outside this guard. Periodic recovery polling also
		// catches node-graph edits which do not propagate a DATA stamp reliably.
		if (!full && documentStamp == lastDocumentStamp && time == lastTime && dynamicRoots.IsEmpty() && recentRoots.IsEmpty() &&
				now - lastWalk < auditMs - 100)
		{
			if (!MaterialsDeferred())
				{ PollMaterials(now, false) iferr_return; }
			return Flush();
		}
		lastDocumentStamp = documentStamp;
		lastTime = time;
		lastWalk = now;
		if (full)
		{
			loadRoots = roots.GetCount();
			for (auto& root : roots)
			{
				if (root.active)
					{ CheckRoot(root) iferr_return; }
				++loadRoot;
				LoadTick() iferr_return;
			}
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
				CheckAncestors(first, now) iferr_return;
				BaseObject *object = first;
				while (object)
				{
					// The edited (selected) objects follow the Live Update policy too: frozen (Manual) or
					// On Release while the mouse is held keeps their last result.
					if (Int *index = rootLookup.FindValue(object))
						{ if (roots[*index].active && now - roots[*index].lastCheck >= 80 && !Deferred(roots[*index]))
							{ CheckRoot(roots[*index]) iferr_return; } }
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
			// Simulations/animation are read from Cinema's already evaluated caches in this
			// main-thread poll, so no cache-to-disk step is needed. A heavy simulation must
			// not freeze the UI: roots are visited round-robin under a time budget (always at
			// least one), the rest are served by the following polls. No root starves.
			{
				const Int count = dynamicRoots.GetCount();
				const UInt64 sliceStart = GetTickCount64();
				for (Int step = 0; step < count; ++step)
				{
					const Int slot = (dynamicCursor + step) % count;
					auto& root = roots[dynamicRoots[slot]];
					if (!root.active || now - root.lastCheck < 80 || Deferred(root))
						continue;
					CheckAncestors(static_cast<BaseObject *>(root.link->GetLink(document)), now) iferr_return;
					CheckRoot(root) iferr_return;
					if (GetTickCount64() - sliceStart >= kDynamicSliceMs && step + 1 < count)
					{
						dynamicCursor = (slot + 1) % count;
						++stats.deferredDynamic;
						break;
					}
				}
			}
			for (Int i = recentRoots.GetCount() - 1; i >= 0; --i)
			{
				auto& root = roots[recentRoots[i]];
				if (!root.active || now - root.lastChange >= 1000)
				{
					root.recentQueued = false;
					recentRoots.Erase(i) iferr_return;
				}
				else { if (now - root.lastCheck >= 80 && !Deferred(root))
				{
					CheckRoot(root) iferr_return;
				} }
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
			if (now - root.lastCheck >= 80 && !Deferred(root))
				{ CheckRoot(root) iferr_return; }
		}
		if (!MaterialsDeferred())
			{ PollMaterials(now, full) iferr_return; }
		LinkingPass() iferr_return;
		CameraFields() iferr_return;
		initialized = true;
		return Flush();
	}

	// SP1: Event-driven updates state
	IncrementalSceneEventDriven events;
	UInt32 lastExecutionFlags = 0;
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
					// SDK semantics: the Normal-only case (3) is flat. A Phong
					// tag is required to activate authored corner normals.
					const Bool expectedSmooth = source == 1 || source == 2 || source == 4;
					if (x.smooth != y.smooth || x.smooth != expectedSmooth)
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
	GePrint(String("Cyclex SDK normals gate: ") + String::IntToString(passed) +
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
											 Bool clay,
											 OcioConverter *converter,
											 String& error,
											 UInt64 iprPasses,
											 const extra::Spec* extraSpec,
											 const UChar* iprWindow)
{
	if (!IncrementalNormalsGate(error))
		return nullptr;
	IncrementalScene *state = nullptr;
	iferr_scope_handler
	{
		if (state)
		{
			state->CaptureFailure("entity registry creation"_s, String(err.ToString()));
			error = state->error;
		}
		else
			error = String("Could not allocate the entity registry: ") + String(err.ToString());
		DeleteObj(state);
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
	state->clay = clay;
	state->iprPasses = iprPasses & aov::ConnectedMask();
	if (extraSpec && extra::Valid(*extraSpec)) state->extraSpec = *extraSpec;
	if (iprWindow) { CopyMem(iprWindow, state->iprWindow, sizeof(state->iprWindow)); state->hasIprWindow = true; }
	state->cycleStarted = GetTickCount64();
	state->MaterialFields(nullptr, 1) iferr_return;
	state->Word(delta::Settings, 1, 0, 1) iferr_return;
	state->Word(delta::Settings, 1, 1, clay ? 1 : 0) iferr_return;
	if (!state->Poll(true) || !state->initialized || !state->updates.IsEmpty())
	{
		error = state->error.IsPopulated() ? state->error : String("Initial state publication did not finish: not enough memory for the scene data, or the transport was busy.");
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
										 String& error, Bool motionOnly)
{
	if (!state || state->document != document)
	{
		error = "Document identity changed."_s;
		return false;
	}
	state->width = width;
	state->height = height;
	state->finalCamera = finalCamera;
	if (!(motionOnly || !::cinecycles::CaptureContext() ? state->PollMotion() : state->Poll(false)))
	{
		error = state->error;
		return false;
	}
	return true;
}
Bool
PollIncrementalRenderSettings(IncrementalScene *state, String& error)
{
 iferr_scope_handler { error=String(err.ToString());return false; };
 if (!state || !::cinecycles::CaptureContext())
 {
  error="Render settings updates require an active IPR registry on the main thread outside Draw."_s;
  return false;
 }
 // Serialize only the effective IPR profile. No geometry/material/camera capture;
 // Flush retains a busy batch and retries it on the next main-thread observation.
 state->RenderSettingsFields() iferr_return;
 if (!state->Flush()) { error=state->error;return false; }
 return true;
}
Bool
PollIncrementalImageResources(IncrementalScene *state, String& error)
{
	if (!state || !::cinecycles::CaptureContext()) return false;
	if (!state->PollImageResources()) { error = state->error; return false; }
	return true;
}
Bool
SetIncrementalClay(IncrementalScene *state, Bool clay, String& error)
{
	if (!::cinecycles::CaptureContext() || !state)
	{
		error = "Clay update requires an active scene registry on the main thread outside Draw."_s;
		return false;
	}
	if (!state->SetClay(clay))
	{
		error = state->error;
		return false;
	}
	return true;
}
String
TakeIncrementalMaterialDiagnostics(IncrementalScene *state)
{
	if (!state || !GeIsMainThread()) return String();
	String result = state->materialDiagnostics;
	state->materialDiagnostics = String();
	return result;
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
void
SetIncrementalAuditInterval(IncrementalScene *state, UInt32 milliseconds)
{
	if (state)
		state->auditMs = milliseconds < 200 ? 200 : milliseconds;
}
void
SetIncrementalLivePolicy(IncrementalScene *state, Int32 geometry, Int32 instances, Int32 materials, Bool interacting)
{
	if (!state)
		return;
	const auto clamp = [](Int32 v) { return UChar(v < 0 ? 0 : (v > 2 ? 2 : v)); };
	state->policyGeometry = clamp(geometry);
	state->policyInstances = clamp(instances);
	state->policyMaterials = clamp(materials);
	state->interacting = interacting;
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
	if (clay || live->clay)
	{
		error = "Disable Clay render to independently validate user material graphs."_s;
		return false;
	}
	// Explicit debug action may capture all meshes. Routine observation never does.
	if (!live->Poll(true) || !live->updates.IsEmpty())
	{
		error = live->error;
		return false;
	}
	if (live->stats.pendingGeometry || live->stats.pendingImages)
	{
		error = "Geometry or image resources are still pending. Retry validation when ready."_s;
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
	// Share only pinned external asset resources, never a shader/parameter or
	// captured mesh. Local file paths and the entire graph are read afresh.
	for (const auto& path : live->imagePaths)
		{ if (path.asset) { fresh.imagePaths.Append(path) iferr_return; } }
	for (const auto& original : live->roots)
		{ if (original.active)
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
            root.curveKnown=original.curveKnown;
            root.volumeKnown=original.volumeKnown;
			root.light = original.light;
			root.index = index;
			root.perPlacement = original.perPlacement;
			if (root.light)
				{ fresh.lightRoots.Append(index) iferr_return; }
			fresh.rootLookup.Insert(source, index) iferr_return;
			for (const auto& old : original.generatedLights)
				{ if (old.active)
				{
					const Int lightIndex = root.generatedLights.GetCount();
					auto& light = root.generatedLights.Append() iferr_return;
					light.path = old.path; light.id = old.id;
					root.lightLookup.Insert(light.path, lightIndex) iferr_return;
				} }
			for (const auto& old : original.surfaces)
			{
				auto& surface = root.surfaces.Append() iferr_return;
				surface.path = old.path;
				root.surfaceLookup.Insert(old.path, root.surfaces.GetCount() - 1) iferr_return;
				surface.id = old.id;
				surface.type = old.type;
				// Share identities, never captured assignment/UV/axis values. Fresh
				// capture independently resolves faces and metadata with the same IDs.
				for (const auto& oldBinding : old.assignments)
				{
					auto& b = surface.assignments.Append() iferr_return;
					b.id = oldBinding.id; b.key = oldBinding.key; b.native = oldBinding.native;
					b.cacheDepth = oldBinding.cacheDepth; b.cacheOrdinal = oldBinding.cacheOrdinal;
					b.tag = BaseLink::Alloc(); b.owner = BaseLink::Alloc();
					if (!b.tag || !b.owner) { BaseLink::Free(b.tag); BaseLink::Free(b.owner); return false; }
					if (b.native) { b.tag->SetLink(oldBinding.tag->GetLink(live->document)); b.owner->SetLink(oldBinding.owner->GetLink(live->document)); }
					// Fresh capture deliberately rebuilds its own projected UV cache.
				}
			}
		} }
	for (const auto& original : live->materials)
		{ if (original.active)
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
		} }
	fresh.MaterialFields(nullptr, 1) iferr_return;
	fresh.Word(delta::Settings, 1, 0, 1) iferr_return;
	fresh.Word(delta::Settings, 1, 1, clay ? 1 : 0) iferr_return;
	if (!fresh.Poll(true))
	{
		error = fresh.error;
		return false;
	}
	if (fresh.stats.pendingImages)
	{
		error = "Image resource changed during independent capture; retry when ready."_s;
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
