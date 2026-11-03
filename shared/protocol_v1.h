#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace cinecycles::protocol
{
	inline constexpr std::uint16_t kVersion = 1;
	inline constexpr std::size_t kHeaderSize = 24;
	inline constexpr std::uint32_t kMaxPayloadSize = 16u * 1024u * 1024u;
	inline constexpr std::size_t kHandshakePayloadSize = 8;
	inline constexpr std::size_t kErrorPayloadPrefixSize = 8;
	inline constexpr std::uint32_t kMaxErrorTextSize = 1024;
	inline constexpr std::uint32_t kFeatureCpu = 1u << 0;
	inline constexpr std::uint32_t kFeatureOptix = 1u << 1;
	inline constexpr std::uint32_t kFeatureProgressive = 1u << 3;
	inline constexpr std::uint32_t kFeaturePersistent = 1u << 10;

	enum class MessageType : std::uint16_t
	{
		Hello = 1,
		HelloAck = 2,
		StartRender = 3,
		UpdateScene = 4,
		UpdateSettings = 5,
		Cancel = 6,
		Stop = 7,
		Progress = 8,
		FrameReady = 9,
		Error = 10,
		FrameAck = 11,
		LoadScene = 13,
		SceneDelta = 14,
		SceneApplied = 15,
		ValidateScene = 16,
		SceneValidated = 17,
		BuildInfo = 18,
		Diagnostic = 19,
		DenoiseFrame = 20,
		PreviewControl = 21,
		PreviewControlApplied = 22,
	};

	enum class ProtocolError : std::uint8_t
	{
		None,
		InvalidHeaderSize,
		InvalidMagic,
		UnsupportedVersion,
		UnknownMessageType,
		PayloadTooLarge,
		InvalidPayloadSize,
		InvalidFieldValue,
	};

	enum class ErrorCode : std::uint16_t
	{
		Unknown = 1,
		UnsupportedProtocol = 2,
		InvalidMessage = 3,
		InvalidScene = 4,
		UnsupportedFeature = 5,
		DeviceUnavailable = 6,
		RenderFailed = 7,
		OutOfMemory = 8,
		Cancelled = 9,
	};

	struct MessageHeader
	{
		MessageType type = MessageType::Hello;
		std::uint32_t payload_size = 0;
		std::uint64_t session_id = 0;
		std::uint32_t request_id = 0;
	};

	struct DecodeResult
	{
		MessageHeader header{};
		ProtocolError error = ProtocolError::None;

		[[nodiscard]] constexpr explicit operator bool() const noexcept
		{
			return error == ProtocolError::None;
		}
	};

	using EncodedHeader = std::array<std::byte, kHeaderSize>;
	using EncodedHandshake = std::array<std::byte, kHandshakePayloadSize>;
	using EncodedErrorPrefix = std::array<std::byte, kErrorPayloadPrefixSize>;

	struct HandshakePayload
	{
		std::uint16_t min_version = kVersion;
		std::uint16_t max_version = kVersion;
		std::uint32_t features = 0;
	};

	struct HandshakeDecodeResult
	{
		HandshakePayload payload{};
		ProtocolError error = ProtocolError::None;

		[[nodiscard]] constexpr explicit operator bool() const noexcept
		{
			return error == ProtocolError::None;
		}
	};

	struct ErrorPayloadPrefix
	{
		ErrorCode code = ErrorCode::Unknown;
		bool recoverable = false;
		std::uint32_t text_size = 0;
	};

	struct ErrorDecodeResult
	{
		ErrorPayloadPrefix payload{};
		ProtocolError error = ProtocolError::None;

		[[nodiscard]] constexpr explicit operator bool() const noexcept
		{
			return error == ProtocolError::None;
		}
	};

	[[nodiscard]] constexpr bool IsKnownMessageType(const std::uint16_t value) noexcept
	{
		return (value >= static_cast<std::uint16_t>(MessageType::Hello) &&
			value <= static_cast<std::uint16_t>(MessageType::FrameAck)) ||
			(value >= 13 && value <= 22);
	}

	[[nodiscard]] constexpr bool IsKnownErrorCode(const std::uint16_t value) noexcept
	{
		return value >= static_cast<std::uint16_t>(ErrorCode::Unknown) &&
			value <= static_cast<std::uint16_t>(ErrorCode::Cancelled);
	}

	[[nodiscard]] constexpr bool IsValidUtf8(const std::span<const std::byte> bytes) noexcept
	{
		std::size_t i = 0;
		while (i < bytes.size())
		{
			const auto first = std::to_integer<std::uint8_t>(bytes[i]);
			if (first <= 0x7fu)
			{
				++i;
				continue;
			}

			std::uint32_t codepoint = 0;
			std::size_t continuation_count = 0;
			if (first >= 0xc2u && first <= 0xdfu)
			{
				codepoint = first & 0x1fu;
				continuation_count = 1;
			}
			else if (first >= 0xe0u && first <= 0xefu)
			{
				codepoint = first & 0x0fu;
				continuation_count = 2;
			}
			else if (first >= 0xf0u && first <= 0xf4u)
			{
				codepoint = first & 0x07u;
				continuation_count = 3;
			}
			else
			{
				return false;
			}

			if (bytes.size() - i <= continuation_count)
				return false;
			for (std::size_t j = 1; j <= continuation_count; ++j)
			{
				const auto next = std::to_integer<std::uint8_t>(bytes[i + j]);
				if ((next & 0xc0u) != 0x80u)
					return false;
				codepoint = (codepoint << 6) | (next & 0x3fu);
			}

			if ((continuation_count == 1 && codepoint < 0x80u) ||
				(continuation_count == 2 && codepoint < 0x800u) ||
				(continuation_count == 3 && codepoint < 0x10000u) ||
				(codepoint >= 0xd800u && codepoint <= 0xdfffu) || codepoint > 0x10ffffu)
				return false;

			i += continuation_count + 1;
		}
		return true;
	}

	[[nodiscard]] constexpr std::uint16_t ReadU16LE(const std::span<const std::byte> bytes,
		const std::size_t offset) noexcept
	{
		return static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[offset])) |
			static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[offset + 1]) << 8);
	}

	[[nodiscard]] constexpr std::uint32_t ReadU32LE(const std::span<const std::byte> bytes,
		const std::size_t offset) noexcept
	{
		return static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset])) |
			(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 1])) << 8) |
			(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 2])) << 16) |
			(static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 3])) << 24);
	}

	[[nodiscard]] constexpr std::uint64_t ReadU64LE(const std::span<const std::byte> bytes,
		const std::size_t offset) noexcept
	{
		return static_cast<std::uint64_t>(ReadU32LE(bytes, offset)) |
			(static_cast<std::uint64_t>(ReadU32LE(bytes, offset + 4)) << 32);
	}

	constexpr void WriteU16LE(const std::uint16_t value, const std::span<std::byte> bytes,
		const std::size_t offset) noexcept
	{
		bytes[offset] = static_cast<std::byte>(value & 0xffu);
		bytes[offset + 1] = static_cast<std::byte>((value >> 8) & 0xffu);
	}

	constexpr void WriteU32LE(const std::uint32_t value, const std::span<std::byte> bytes,
		const std::size_t offset) noexcept
	{
		for (std::size_t i = 0; i < 4; ++i)
			bytes[offset + i] = static_cast<std::byte>((value >> (i * 8)) & 0xffu);
	}

	constexpr void WriteU64LE(const std::uint64_t value, const std::span<std::byte> bytes,
		const std::size_t offset) noexcept
	{
		for (std::size_t i = 0; i < 8; ++i)
			bytes[offset + i] = static_cast<std::byte>((value >> (i * 8)) & 0xffu);
	}

	[[nodiscard]] constexpr bool EncodeHandshake(const HandshakePayload& payload,
		EncodedHandshake& output, ProtocolError& error) noexcept
	{
		if (payload.min_version == 0 || payload.min_version > payload.max_version)
		{
			error = ProtocolError::InvalidFieldValue;
			return false;
		}

		auto bytes = std::span<std::byte>(output);
		WriteU16LE(payload.min_version, bytes, 0);
		WriteU16LE(payload.max_version, bytes, 2);
		WriteU32LE(payload.features, bytes, 4);
		error = ProtocolError::None;
		return true;
	}

	[[nodiscard]] constexpr HandshakeDecodeResult DecodeHandshake(
		const std::span<const std::byte> bytes) noexcept
	{
		if (bytes.size() != kHandshakePayloadSize)
			return {{}, ProtocolError::InvalidPayloadSize};

		const HandshakePayload payload{ReadU16LE(bytes, 0), ReadU16LE(bytes, 2), ReadU32LE(bytes, 4)};
		if (payload.min_version == 0 || payload.min_version > payload.max_version)
			return {{}, ProtocolError::InvalidFieldValue};

		return {payload, ProtocolError::None};
	}

	[[nodiscard]] constexpr bool EncodeErrorPrefix(const ErrorPayloadPrefix& payload,
		EncodedErrorPrefix& output, ProtocolError& error) noexcept
	{
		const auto raw_code = static_cast<std::uint16_t>(payload.code);
		if (!IsKnownErrorCode(raw_code) || payload.text_size > kMaxErrorTextSize)
		{
			error = ProtocolError::InvalidFieldValue;
			return false;
		}

		auto bytes = std::span<std::byte>(output);
		WriteU16LE(raw_code, bytes, 0);
		bytes[2] = payload.recoverable ? std::byte{1} : std::byte{0};
		bytes[3] = std::byte{0};
		WriteU32LE(payload.text_size, bytes, 4);
		error = ProtocolError::None;
		return true;
	}

	[[nodiscard]] constexpr ErrorDecodeResult DecodeErrorPrefix(
		const std::span<const std::byte> bytes) noexcept
	{
		if (bytes.size() < kErrorPayloadPrefixSize)
			return {{}, ProtocolError::InvalidPayloadSize};

		const auto raw_code = ReadU16LE(bytes, 0);
		const auto recoverable = std::to_integer<std::uint8_t>(bytes[2]);
		const auto reserved = std::to_integer<std::uint8_t>(bytes[3]);
		const auto text_size = ReadU32LE(bytes, 4);
		if (!IsKnownErrorCode(raw_code) || recoverable > 1 || reserved != 0 ||
			text_size > kMaxErrorTextSize || bytes.size() != kErrorPayloadPrefixSize + text_size ||
			!IsValidUtf8(bytes.subspan(kErrorPayloadPrefixSize)))
			return {{}, ProtocolError::InvalidFieldValue};

		return {{static_cast<ErrorCode>(raw_code), recoverable == 1, text_size}, ProtocolError::None};
	}

	[[nodiscard]] constexpr bool EncodeHeader(const MessageHeader& header, EncodedHeader& output,
		ProtocolError& error) noexcept
	{
		const auto raw_type = static_cast<std::uint16_t>(header.type);
		if (!IsKnownMessageType(raw_type))
		{
			error = ProtocolError::UnknownMessageType;
			return false;
		}
		if (header.payload_size > kMaxPayloadSize)
		{
			error = ProtocolError::PayloadTooLarge;
			return false;
		}

		auto bytes = std::span<std::byte>(output);
		bytes[0] = std::byte{'C'};
		bytes[1] = std::byte{'C'};
		bytes[2] = std::byte{'Y'};
		bytes[3] = std::byte{'1'};
		WriteU16LE(kVersion, bytes, 4);
		WriteU16LE(raw_type, bytes, 6);
		WriteU32LE(header.payload_size, bytes, 8);
		WriteU64LE(header.session_id, bytes, 12);
		WriteU32LE(header.request_id, bytes, 20);
		error = ProtocolError::None;
		return true;
	}

	[[nodiscard]] constexpr DecodeResult DecodeHeader(const std::span<const std::byte> bytes) noexcept
	{
		if (bytes.size() != kHeaderSize)
			return {{}, ProtocolError::InvalidHeaderSize};
		if (bytes[0] != std::byte{'C'} || bytes[1] != std::byte{'C'} ||
			bytes[2] != std::byte{'Y'} || bytes[3] != std::byte{'1'})
			return {{}, ProtocolError::InvalidMagic};
		if (ReadU16LE(bytes, 4) != kVersion)
			return {{}, ProtocolError::UnsupportedVersion};

		const auto raw_type = ReadU16LE(bytes, 6);
		if (!IsKnownMessageType(raw_type))
			return {{}, ProtocolError::UnknownMessageType};

		const auto payload_size = ReadU32LE(bytes, 8);
		if (payload_size > kMaxPayloadSize)
			return {{}, ProtocolError::PayloadTooLarge};

		return {{static_cast<MessageType>(raw_type), payload_size,
			ReadU64LE(bytes, 12), ReadU32LE(bytes, 20)}, ProtocolError::None};
	}
}
