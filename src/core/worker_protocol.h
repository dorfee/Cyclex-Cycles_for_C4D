	bool lightDesc = false, pause_capability = false, curveDesc = false, volumeDesc = false, metal_backend = false;
		volumeDesc = delta::volumes::HasCapability(reinterpret_cast<const char *>(response), size - 1);
		{const char message[] = "Worker lacks CurveDesc=2. Update plugin and worker together for native curves.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		if (o.incremental && delta::RequiresVolumes(o.payload, o.payload_size) && !volumeDesc)
		{const char message[] = "Worker lacks VolumeDesc=1 (Cycles built without OpenVDB/NanoVDB). Update plugin and worker together for volume grids.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
			const bool depth_frame = size >= 40 && Get32(response + 28) == 3;
			const unsigned long long expected = static_cast<unsigned long long>(o.width) * o.height * (aux_frame ? 40 : (depth_frame ? 16ull + 4ull * (aov::Channels(o.passes) + o.extra_channels) : 16));
			if (depth_frame && (!(agreed & render::kDepthFeature) || !o.depth || (!o.passes && !o.extra_channels))) return Result::ProtocolFailed;
					Get32(response + 24) != o.width * 16 || Get32(response + 28) != (aux_frame ? 2u : (depth_frame ? 3u : 1u)) ||
				bool depth_copied = true; // AOV planes first: the IPR attaches them to the RGBA frame it receives next.
				if (depth_frame && o.depth) {const auto *rgba = static_cast<const float *>(pixels);const auto count = static_cast<unsigned long long>(o.width) * o.height;depth_copied = o.depth(o.context, rgba + count * 4, o.width, o.height);}
							o.revision, Get64(response + 48 + name_size + (streaming ? 12 : 0)),
							Get64(response + 48 + name_size + (streaming ? 20 : 8)), Get64(response + 8))
				if (!aux_copied || !depth_copied) return Result::FrameFailed;
