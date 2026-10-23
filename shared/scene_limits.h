// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// SDK-neutral sizes shared by exporter, transport and decoder. Control messages
// retain their 16 MiB bound; large immutable snapshots use a separate mapping.
namespace cinecycles::scene_limits
{
inline constexpr unsigned kMaxSnapshotBytes = 256u * 1024u * 1024u;
inline constexpr unsigned kInlinePayloadBytes = 16u * 1024u * 1024u;
inline constexpr unsigned kFeatureMappedScene = 1u << 8;
inline constexpr unsigned kMappedSchema = 0; // START_RENDER envelope, not scene schema.
}
