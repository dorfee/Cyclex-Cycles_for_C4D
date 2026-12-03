// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Light Group passes (Cycles lightgroup Combined passes) and Puzzle Mattes resolved from
// Cycles Cryptomatte Object ranks: R/G/B = summed coverage of the objects whose Pass Index
// equals the matte's R/G/B ID. Reuses Cycles' own object name hash (scene/object.cpp).
#include "shared/extra_passes.h"
#include "scene/background.h"
#include "scene/film.h"
#include "scene/object.h"
#include "scene/pass.h"
#include "scene/scene.h"
#include "util/murmurhash.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinecycles::worker::extra_passes {
namespace x = cinecycles::extra;
inline std::string LightGroupName(unsigned hash)
{
  if (!hash) return std::string();
  char text[16];
  std::snprintf(text, sizeof(text), "lg%08x", hash);
  return text;
}
inline std::string LightGroupPassName(unsigned hash) { return "cx_" + LightGroupName(hash); }
// Remainder: every emitter (object, light, World) without a light group.
constexpr const char* kRemainder = "lg_rest";
inline std::string RemainderPassName() { return std::string("cx_") + kRemainder; }
inline std::string CryptoPassName(unsigned layer)
{
  char text[32];
  std::snprintf(text, sizeof(text), "CryptoObject%02u", layer);
  return text;
}
inline std::uint32_t Bits(float f)
{
  std::uint32_t b;
  std::memcpy(&b, &f, 4);
  return b;
}
// Creates the passes of a new session (Cycles passes are fixed per session).
inline void CreatePasses(ccl::Scene& scene, const x::Spec& spec)
{
  for (unsigned i = 0; i < spec.groups; ++i) {
    auto* pass = scene.create_node<ccl::Pass>();
    pass->set_name(ccl::ustring(LightGroupPassName(spec.group[i])));
    pass->set_type(ccl::PASS_COMBINED);
    pass->set_lightgroup(ccl::ustring(LightGroupName(spec.group[i])));
    pass->set_mode(ccl::PassMode::NOISY);
  }
  if (spec.remainder) {
    auto* pass = scene.create_node<ccl::Pass>();
    pass->set_name(ccl::ustring(RemainderPassName()));
    pass->set_type(ccl::PASS_COMBINED);
    pass->set_lightgroup(ccl::ustring(kRemainder));
    pass->set_mode(ccl::PassMode::NOISY);
  }
  if (spec.mattes) {
    scene.film->set_cryptomatte_passes(ccl::CRYPT_OBJECT);
    scene.film->set_cryptomatte_depth(int(x::kCryptoLayers));
    for (unsigned i = 0; i < x::kCryptoLayers; ++i) {
      auto* pass = scene.create_node<ccl::Pass>();
      pass->set_name(ccl::ustring(CryptoPassName(i)));
      pass->set_type(ccl::PASS_CRYPTOMATTE);
      pass->set_mode(ccl::PassMode::NOISY);
    }
  }
}
// After each sync: objects and World without a group join the Remainder group (if requested).
inline void ApplyRemainder(ccl::Scene& scene, const x::Spec& spec)
{
  if (!spec.remainder) return;
  const ccl::ustring rest(kRemainder);
  for (ccl::Object* object : scene.objects)
    if (object->get_lightgroup().empty()) { object->set_lightgroup(rest); object->tag_update(&scene); }
  if (scene.background->get_lightgroup().empty()) { scene.background->set_lightgroup(rest); scene.background->tag_update(&scene); }
}
// Cryptomatte object id bits -> Pass Index, rebuilt after each scene sync (before rendering).
using MatteLookup = std::unordered_map<std::uint32_t, unsigned>;
inline void BuildLookup(const ccl::Scene& scene, const x::Spec& spec, MatteLookup& lookup)
{
  lookup.clear();
  if (!spec.mattes) return;
  for (const ccl::Object* object : scene.objects) {
    const unsigned id = unsigned(object->get_pass_id());
    if (!id) continue;
    bool wanted = false;
    for (unsigned m = 0; m < spec.mattes && !wanted; ++m)
      for (unsigned c = 0; c < 3; ++c) wanted = wanted || spec.ids[m][c] == id;
    if (!wanted) continue;
    const std::string& name = object->name.string();
    const std::uint32_t hash = ccl::util_murmur_hash3(name.c_str(), int(name.length()), 0);
    lookup[Bits(ccl::util_hash_to_float(hash))] = id;
  }
}
// ranks: kCryptoLayers planes of 4 floats per pixel (id, weight, id, weight), count pixels each.
// out: spec.mattes planes of 3 floats per pixel.
inline void ResolveMattes(const x::Spec& spec, const MatteLookup& lookup, const std::vector<std::vector<float>>& ranks,
                          size_t count, std::vector<std::vector<float>>& out)
{
  out.assign(spec.mattes, std::vector<float>(count * 3, 0.0f));
  if (lookup.empty()) return;
  for (size_t p = 0; p < count; ++p)
    for (const auto& layer : ranks)
      for (unsigned r = 0; r < 2; ++r) {
        const float weight = layer[p * 4 + r * 2 + 1];
        if (!(weight > 0)) continue;
        const auto it = lookup.find(Bits(layer[p * 4 + r * 2]));
        if (it == lookup.end()) continue;
        for (unsigned m = 0; m < spec.mattes; ++m)
          for (unsigned c = 0; c < 3; ++c)
            if (spec.ids[m][c] == it->second) out[m][p * 3 + c] += weight;
      }
  for (auto& plane : out)
    for (float& v : plane) v = v > 1 ? 1 : v;
}
}
