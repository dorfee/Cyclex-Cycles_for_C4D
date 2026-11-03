// SPDX-License-Identifier: GPL-3.0-or-later
#include "shared/protocol_v1.h"
#include "shared/preview_control.h"
#include <array>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace p = cinecycles::protocol;
namespace
{
int checks = 0;
int failures = 0;
#define CHECK(expression) do { ++checks; if (!(expression)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #expression); } } while (false)

std::vector<std::byte> Bytes(std::initializer_list<unsigned int> input)
{
    std::vector<std::byte> result;
    for (auto value : input)
        result.push_back(static_cast<std::byte>(value));
    return result;
}

void HeaderTests()
{
    // Literal wire fixture is independent of the encoder and LE helper functions.
    const auto golden = Bytes({0x43, 0x43, 0x59, 0x31, 1, 0, 3, 0,
        0x78, 0x56, 0x34, 0, 8, 7, 6, 5, 4, 3, 2, 1, 0xef, 0xcd, 0xab, 0x89});
    const auto decoded = p::DecodeHeader(golden);
    CHECK(decoded);
    CHECK(decoded.header.type == p::MessageType::StartRender);
    CHECK(decoded.header.payload_size == 0x00345678u);
    CHECK(decoded.header.session_id == 0x0102030405060708ull);
    CHECK(decoded.header.request_id == 0x89abcdefu);
    p::EncodedHeader output{};
    p::ProtocolError error = p::ProtocolError::InvalidMagic;
    CHECK(p::EncodeHeader(decoded.header, output, error));
    CHECK(error == p::ProtocolError::None);
    CHECK(std::equal(output.begin(), output.end(), golden.begin(), golden.end()));

    for (std::size_t size = 0; size < p::kHeaderSize; ++size)
        CHECK(p::DecodeHeader(std::span(golden).first(size)).error == p::ProtocolError::InvalidHeaderSize);
    auto bad = golden;
    bad.push_back(std::byte{0});
    CHECK(p::DecodeHeader(bad).error == p::ProtocolError::InvalidHeaderSize);
    for (std::size_t index = 0; index < 4; ++index)
    {
        bad = golden;
        bad[index] ^= std::byte{1};
        CHECK(p::DecodeHeader(bad).error == p::ProtocolError::InvalidMagic);
    }
    bad = golden;
    bad[4] = std::byte{2};
    CHECK(p::DecodeHeader(bad).error == p::ProtocolError::UnsupportedVersion);
    for (auto type : {0u, 12u, 65535u})
    {
        bad = golden;
        bad[6] = static_cast<std::byte>(type & 255u);
        bad[7] = static_cast<std::byte>(type >> 8);
        CHECK(p::DecodeHeader(bad).error == p::ProtocolError::UnknownMessageType);
        auto header = decoded.header;
        header.type = static_cast<p::MessageType>(type);
        CHECK(!p::EncodeHeader(header, output, error));
        CHECK(error == p::ProtocolError::UnknownMessageType);
    }
    auto header = decoded.header;
    for (auto size : {0u, p::kMaxPayloadSize})
    {
        header.payload_size = size;
        CHECK(p::EncodeHeader(header, output, error));
        CHECK(p::DecodeHeader(output).header.payload_size == size);
    }
    header.payload_size = p::kMaxPayloadSize + 1;
    CHECK(!p::EncodeHeader(header, output, error));
    CHECK(error == p::ProtocolError::PayloadTooLarge);
    bad = golden;
    bad[8] = std::byte{1}; bad[9] = std::byte{0}; bad[10] = std::byte{0}; bad[11] = std::byte{1};
    CHECK(p::DecodeHeader(bad).error == p::ProtocolError::PayloadTooLarge);
    for (unsigned int type = 1; type <= 11; ++type)
    {
        header.type = static_cast<p::MessageType>(type);
        header.payload_size = 0;
        CHECK(p::EncodeHeader(header, output, error));
        CHECK(p::DecodeHeader(output).header.type == header.type);
    }
}

// A literal command fixture checks the independently documented 24-byte ABI,
// including reserved fields. Never executes the worker or Cinema.
void PreviewControlTests()
{
    namespace pc = cinecycles::preview_control;
    const std::array<unsigned char, 24> golden = {
        1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0, 1,0,0,0, 0,0,0,0
    };
    CHECK(pc::Valid(golden.data(), unsigned(golden.size())));
    CHECK(!pc::Valid(nullptr, 24));
    for (unsigned n = 0; n < 24; ++n) CHECK(!pc::Valid(golden.data(), n));
    CHECK(!pc::Valid(golden.data(), 25));
    std::array<unsigned char, 24> encoded{};
    pc::Encode(encoded.data(), 1, 2, true);
    CHECK(encoded == golden);
    for (unsigned offset : {0u, 8u}) {
        auto bad = golden; bad[offset] = 0;
        CHECK(!pc::Valid(bad.data(), 24)); // zero epoch/sequence
    }
    for (unsigned offset : {17u,18u,19u,20u,21u,22u,23u}) {
        auto bad = golden; bad[offset] = 1;
        CHECK(!pc::Valid(bad.data(), 24));
    }
    auto bad = golden; bad[16] = 2;
    CHECK(!pc::Valid(bad.data(), 24));
    bad = golden; bad[15] = 0x80;
    CHECK(!pc::Valid(bad.data(), 24)); // packed sequence cannot overflow
    pc::Encode(encoded.data(), 1, pc::kMaxSequence, false);
    CHECK(pc::Valid(encoded.data(), 24));
    for (const char* text : {"PreviewControl=1", "worker=x PreviewControl=1 LightDesc=1"})
        CHECK(pc::HasCapability(text, unsigned(std::strlen(text))));
    for (const char* text : {"", "PreviewControl=10", "XPreviewControl=1", "PreviewControl=1X", "PreviewControl=0"})
        CHECK(!pc::HasCapability(text, unsigned(std::strlen(text))));
    CHECK(!pc::HasCapability(nullptr, 15));
    CHECK(p::IsKnownMessageType(pc::kRequest) && p::IsKnownMessageType(pc::kApplied));
    static_assert(unsigned(p::MessageType::PreviewControl) == pc::kRequest, "Request ID must match the transport");
    static_assert(unsigned(p::MessageType::PreviewControlApplied) == pc::kApplied, "ACK ID must match the transport");
}

void HandshakeTests()
{
    const auto golden = Bytes({1, 0, 1, 0, 3, 0, 0, 0});
    const auto decoded = p::DecodeHandshake(golden);
    CHECK(decoded);
    CHECK(decoded.payload.min_version == 1 && decoded.payload.max_version == 1);
    CHECK(decoded.payload.features == (p::kFeatureCpu | p::kFeatureOptix));
    p::EncodedHandshake output{};
    p::ProtocolError error{};
    CHECK(p::EncodeHandshake(decoded.payload, output, error));
    CHECK(std::equal(output.begin(), output.end(), golden.begin(), golden.end()));
    for (std::size_t size = 0; size < 8; ++size)
        CHECK(p::DecodeHandshake(std::span(golden).first(size)).error == p::ProtocolError::InvalidPayloadSize);
    auto bad = golden;
    bad.push_back(std::byte{0});
    CHECK(p::DecodeHandshake(bad).error == p::ProtocolError::InvalidPayloadSize);
    for (auto range : {Bytes({0, 0, 1, 0, 0, 0, 0, 0}), Bytes({2, 0, 1, 0, 0, 0, 0, 0})})
        CHECK(p::DecodeHandshake(range).error == p::ProtocolError::InvalidFieldValue);
    CHECK(!p::EncodeHandshake({0, 1, 0}, output, error));
    CHECK(!p::EncodeHandshake({2, 1, 0}, output, error));
    // Unknown feature bits and future ranges survive decoding; negotiation is a separate layer.
    CHECK(p::DecodeHandshake(Bytes({2, 0, 3, 0, 0, 0, 0, 0x80})));
}

void ErrorTests()
{
    const auto golden = Bytes({7, 0, 1, 0, 2, 0, 0, 0, 0x4f, 0x4b});
    const auto decoded = p::DecodeErrorPrefix(golden);
    CHECK(decoded);
    CHECK(decoded.payload.code == p::ErrorCode::RenderFailed);
    CHECK(decoded.payload.recoverable && decoded.payload.text_size == 2);
    p::EncodedErrorPrefix output{};
    p::ProtocolError error{};
    CHECK(p::EncodeErrorPrefix(decoded.payload, output, error));
    CHECK(std::equal(output.begin(), output.end(), golden.begin(), golden.begin() + 8));
    for (std::size_t size = 0; size < 8; ++size)
        CHECK(p::DecodeErrorPrefix(std::span(golden).first(size)).error == p::ProtocolError::InvalidPayloadSize);
    for (std::size_t index : {0u, 2u, 3u, 4u})
    {
        auto bad = golden;
        bad[index] = std::byte{0xff};
        CHECK(!p::DecodeErrorPrefix(bad));
    }
    CHECK(!p::DecodeErrorPrefix(std::span(golden).first(9)));
    CHECK(!p::DecodeErrorPrefix(std::span(golden).first(8)));
    auto bad = golden;
    bad.push_back(std::byte{0});
    CHECK(!p::DecodeErrorPrefix(bad));
    CHECK(!p::EncodeErrorPrefix({static_cast<p::ErrorCode>(0), false, 0}, output, error));
    CHECK(!p::EncodeErrorPrefix({p::ErrorCode::Unknown, false, 1025}, output, error));
    auto boundary = Bytes({1, 0, 0, 0, 0, 4, 0, 0});
    boundary.resize(1032, std::byte{'x'});
    CHECK(p::DecodeErrorPrefix(boundary));
    boundary[4] = std::byte{1};
    boundary.push_back(std::byte{'x'});
    CHECK(!p::DecodeErrorPrefix(boundary));
    CHECK(p::DecodeErrorPrefix(Bytes({1, 0, 0, 0, 0, 0, 0, 0})));
    CHECK(p::DecodeErrorPrefix(Bytes({1, 0, 0, 0, 4, 0, 0, 0, 0xf0, 0x9f, 0x98, 0x80})));
    CHECK(!p::DecodeErrorPrefix(Bytes({1, 0, 0, 0, 2, 0, 0, 0, 0xc0, 0xaf})));
}

void Utf8Tests()
{
    CHECK(p::IsValidUtf8({}));
    for (const auto& valid : {Bytes({0, 0x7f}), Bytes({0xc2, 0x80}), Bytes({0xe0, 0xa0, 0x80}), Bytes({0xf4, 0x8f, 0xbf, 0xbf})})
        CHECK(p::IsValidUtf8(valid));
    for (const auto& invalid : {Bytes({0x80}), Bytes({0xc0, 0x80}), Bytes({0xc1, 0xbf}),
        Bytes({0xc2}), Bytes({0xc2, 0x7f}), Bytes({0xe0, 0x80, 0x80}), Bytes({0xed, 0xa0, 0x80}),
        Bytes({0xf0, 0x80, 0x80, 0x80}), Bytes({0xf4, 0x90, 0x80, 0x80}), Bytes({0xf5, 0x80, 0x80, 0x80}), Bytes({0xff})})
        CHECK(!p::IsValidUtf8(invalid));
    const auto scalar = Bytes({0xf0, 0x9f, 0x98, 0x80});
    for (std::size_t size = 1; size < scalar.size(); ++size)
        CHECK(!p::IsValidUtf8(std::span(scalar).first(size)));
}
}

int main()
{
    HeaderTests();
    PreviewControlTests();
    HandshakeTests();
    ErrorTests();
    Utf8Tests();
    std::printf("protocol_v1: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
