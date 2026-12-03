// SPDX-License-Identifier: GPL-3.0-or-later
// SDK2026.3 urlfile_cache.h ready adapter for libraries requiring fopen paths.
// Included in material_nodes.cpp. No document, graph, bitmap or C4D pointer
// crosses the background job; the SDK cache entry pins the resolved file.
namespace
{
struct MaterialImageJob
{
	maxon::JobRef job;
	maxon::StrongRef<MaterialImageResolution> result;
};
maxon::BaseArray<MaterialImageJob> g_imageJobs; // Main-thread submission/shutdown.
// Shader ball capture only (main thread): the material is a clone inside res/preview/Shaderball.c4d,
// so its relative images ("relative:///tex.png") are searched from the owner document as well.
Filename g_ballImageDirectory;

maxon::Result<Bool> ResolveImagePath(const maxon::Url& url, BaseDocument *document,
	maxon::BaseArray<MaterialImagePath> *paths, String& filename, Bool *rejected)
{
	iferr_scope;
	filename = String();
	if (url.IsEmpty()) return true; // Deliberately empty input, not a missing file.
	const Bool relative = url.GetScheme() == maxon::URLSCHEME_RELATIVE;
	const Bool local = url.GetScheme() == maxon::URLSCHEME_FILESYSTEM || relative;
 auto* netContext=document?document->GetNetRenderDocumentContext():nullptr;
 NetRenderService* netService=netContext?netContext->_service:nullptr;
 Bool netMissing=false;
	const String key(url.GetUrl());
	const Filename directory = document ? document->GetDocumentPath() : Filename();
	// The owner directory is part of the cache key: balls of different projects share one capture.
	const String documentKey = g_ballImageDirectory.IsPopulated() ?
		directory.GetString() + String("|") + g_ballImageDirectory.GetString() : directory.GetString();
	MaterialImagePath *entry = nullptr;
	if (paths)
	{
		for (auto& item : *paths)
			if (item.source == key && item.document == documentKey) { entry = &item; break; }
		if (!entry)
		{
			auto& created = paths->Append() iferr_return;
			entry = &created;
			entry->source = key;
			entry->document = documentKey;
			entry->relative = relative;
		}
	}
	if (local)
	{
		if (entry && entry->resolved.IsPopulated()) { filename = entry->resolved; return true; }
		const Filename source = cinema::MaxonConvert(url);
		if (source.GetString().IsEmpty()) return true;
		Filename resolved;
		if (GenerateTexturePath(directory, source, Filename(), &resolved)) filename = resolved.GetString();
		else if (relative && g_ballImageDirectory.IsPopulated() &&
			GenerateTexturePath(g_ballImageDirectory, source, Filename(), &resolved)) filename = resolved.GetString();
		else if (!relative) filename = source.GetString();
		else if (directory.IsPopulated()) filename = (directory + source).GetString();
		else return RejectMaterialInput(rejected, "Cannot resolve relative image in an unsaved document. Choose an absolute file path."_s);
        netMissing=netService&&!GeFExist(Filename(filename));
        if(!netMissing){if(entry)entry->resolved=filename;return true;}
        filename=String();
	}
	const auto scheme = url.GetScheme();
	if (!netMissing && scheme != maxon::Id("asset") && scheme != maxon::Id("preset") && scheme != maxon::Id("ramdisk"))
		return RejectMaterialInput(rejected, "Unsupported image URL scheme. Choose a disk file or an Asset Browser file (asset URL)."_s);
	if (!entry)
		return RejectMaterialInput(rejected, "Asset images require the incremental IPR resource cache."_s);
	const UInt64 now = UInt64(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
	if (entry->asset && entry->asset->ready.load(std::memory_order_acquire) &&
		entry->asset->failure && now - entry->attemptMs >= 5000)
		entry->asset = nullptr; // A newly downloaded/available asset can recover without Reload.
	if (!entry->asset)
	{
		// Prune only by an atomic completion marker: Wait(0) can assist jobs on
		// the caller. Never wait/normalize/copy asset content in Draw or Timer.
		for (Int i = g_imageJobs.GetCount(); i-- > 0;)
			if (g_imageJobs[i].result->ready.load(std::memory_order_acquire))
				g_imageJobs.Erase(i) iferr_return;
		if (g_imageJobs.GetCount() >= 4) return false;
		maxon::StrongRef<MaterialImageResolution> request = NewObj(MaterialImageResolution) iferr_return;
		request->source = url;
		maxon::JobRef job = maxon::JobRef::Create([request,netService]() -> maxon::Result<void>
		{
			iferr_scope_handler
			{
				request->failure = err;
                return maxon::OK;
            };
            // Publish every SDK return path, including an explicit missing-asset
            // result below. Owned data becomes visible only after release.
            finally { request->ready.store(true,std::memory_order_release); };
            if(netService){
                Filename downloaded;
                iferr(NetRenderGetAssetFromServer(netService,cinema::MaxonConvert(request->source),downloaded,SERVERMESSAGE::WARNING,const_cast<maxon::ThreadInterface*>(maxon::ThreadInterface::GetCurrentThread())))
                {if(err.IsInstanceOf<maxon::OutOfMemoryError>()){iferr_throw(err);}}
                else if(downloaded.IsPopulated()&&GeFExist(downloaded)){request->path=downloaded.GetString();return maxon::OK;}
            }
            if(request->source.GetScheme()==maxon::URLSCHEME_ASSET)
            {
                // Parse by public SDK, retaining repository scope and version.
                // The URL name/db query is diagnostic metadata, not a disk path.
                const auto dependency=maxon::AssetInterface::GetDependencyFromAssetUrl(request->source) iferr_return;
                auto repository=maxon::AssetInterface::GetRepositoryScope(request->source) iferr_return;
                if(!repository)repository=maxon::AssetInterface::GetUserPrefsRepository();
                if(!repository)
                {
                    request->failure=maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Image asset repository unavailable."_s);
                    return maxon::OK;
                }
                const auto type=dependency.assetTypeId.IsEmpty()?maxon::AssetTypes::File().GetId():dependency.assetTypeId;
                const auto asset=repository.FindLatestAsset(type,dependency.assetIdAndVersion.Get<0>(),
                    dependency.assetIdAndVersion.Get<1>(),maxon::ASSET_FIND_MODE::NONE) iferr_return;
                if(!asset)
                {
                    // A null lookup is documented absence, not an arbitrary SDK
                    // exception. Convert just this case to recoverable input rejection.
                    request->failure=maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
                        "Image asset not found in available repositories: "_s+request->source.GetUrl());
                    return maxon::OK;
                }
            }
			// Reuse the SDK cache, including its I/O handlers for asset/preset URLs.
			// It preserves access while the scene's entry retains this handle.
			request->cache = maxon::UrlFileCacheInterface::FindOrCreateUrl(request->source) iferr_return;
			request->path = request->cache.GetCacheUrl().GetSystemPath() iferr_return;
            return maxon::OK;
		}) iferr_return;
		auto& tracked = g_imageJobs.Append() iferr_return;
		tracked.job = job;
		tracked.result = request;
		entry->asset = request;
		entry->completionObserved = false;
		entry->attemptMs = now;
		job.Enqueue(maxon::JobQueueInterface::GetServiceIOQueue());
	}
	if (!entry->asset->ready.load(std::memory_order_acquire)) return false;
	const auto& request = entry->asset;
	if (request->failure)
	{
		const auto& failure = request->failure;
		// A resource that cannot be resolved is local to the inputs that read it. The asset system
		// reports absence with different error classes depending on the repository state (missing
		// lookup, URL scheme handler, cache), so the class must not decide about the whole scene.
		// Only exhausted memory stays fatal. The 5 s retry above recovers a late download.
		if (!failure.IsInstanceOf<maxon::OutOfMemoryError>())
			return RejectMaterialInput(rejected, "Cannot resolve image resource: "_s + failure.ToString());
		return failure;
	}
	filename = String(request->path);
	if (filename.IsEmpty())
		return RejectMaterialInput(rejected, "Image resource resolved to an empty disk path."_s);
	return true;
}

void StopImagePathJobs()
{
	// Module teardown only, after live scenes are stopped. Never called by IPR
	// capture, polling, ordinary scene release or a material edit.
	for (auto& entry : g_imageJobs) entry.job.CancelAndWait();
	g_imageJobs.Reset();
}
}
void SetBallImageDirectory(const Filename& directory) { g_ballImageDirectory = directory; }
