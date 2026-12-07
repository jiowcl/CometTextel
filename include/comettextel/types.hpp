/**
 * @file types.hpp
 * @brief Common types, enums, and error codes for the CometTextel library.
 *
 * @author Ji-Feng Tsai (Jiowcl)
 * @email jiowcl@gmail.com
 * @copyright Copyright (c) 2026 Jiowcl. All rights reserved.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <system_error>

#include "comettextel/export.hpp"

namespace comettextel {

/**
 * @brief Alphabet used for the TP-User-Data field (TP-DCS).
 */
enum class DataCoding : std::uint8_t {
    Gsm7Bit = 0,   ///< GSM 03.38 7-bit default alphabet (UTF-8 at Message::user_data)
    EightBit = 4,  ///< 8-bit data
    Ucs2 = 8       ///< UCS-2 (UTF-16BE) text
};

/**
 * @brief Result of waiting for a modem textual response.
 */
enum class ModemResponse : std::int8_t {
    Wait = 0,   ///< More data may still arrive
    Ok = 1,     ///< Final OK received
    Error = -1  ///< CMS/CME or generic ERROR
};

/**
 * @brief Library-specific error conditions.
 */
enum class Errc : int {
    Ok = 0,
    InvalidArgument,
    NotOpen,
    AlreadyOpen,
    IoFailure,
    Timeout,
    ModemRejected,
    EncodeFailure,
    DecodeFailure,
    Unsupported
};

/**
 * @brief Error category for @ref Errc.
 * @return The error category.
 */
class ErrorCategory final : public std::error_category {
public:
    [[nodiscard]] const char* name() const noexcept override;
    [[nodiscard]] std::string message(int condition) const override;
};

/**
 * @brief Returns the singleton error category for this library.
 * @return The error category.
 */
[[nodiscard]] COMETTEXTEL_API const std::error_category& error_category() noexcept;

/**
 * @brief Creates an error_code from @ref Errc.
 * @param e The error code.
 * @return The error code.
 */
[[nodiscard]] inline std::error_code make_error_code(Errc e) noexcept
{
    return {static_cast<int>(e), error_category()};
}

/**
 * @brief Kind of single-line inbox / status-report storage indication URC.
 */
enum class InboundIndicationKind : std::uint8_t {
    MessageStored = 0,      ///< @c +CMTI — new SMS stored in modem memory
    StatusReportStored = 1  ///< @c +CDSI — SMS-STATUS-REPORT stored in memory
};

/**
 * @brief Parsed @c +CMTI / @c +CDSI indication (memory name + index).
 */
struct InboundIndication {
    InboundIndicationKind kind{InboundIndicationKind::MessageStored};
    std::string memory; ///< Storage name, for example @c "SM" or @c "ME"
    std::int16_t index{-1}; ///< Storage index from the indication line
};

/**
 * @brief Short message parameters shared by PDU encode and decode paths.
 */
struct Message {
    std::string service_center; ///< SMSC address digits (SCA), optional leading '+'
    std::string peer_address;   ///< Destination (TP-DA) or originator (TP-RA)
    std::uint8_t protocol_id{0}; ///< TP-PID
    DataCoding coding{DataCoding::Ucs2}; ///< TP-DCS
    std::string service_timestamp; ///< TP-SCTS (receive/status-report path)
    std::string user_data; ///< Decoded TP-UD text / bytes as characters (UDH stripped when present)
    std::int16_t index{-1}; ///< Storage index when listing messages
    bool has_udh{false}; ///< True when TP-UDHI was set (header skipped from user_data)
    bool is_concatenated{false}; ///< True when a concat IE (0x00 / 0x08) was found in the UDH
    std::uint16_t concat_ref{0}; ///< Concatenation reference number
    std::uint8_t concat_total{0}; ///< Total segments (valid when is_concatenated)
    std::uint8_t concat_seq{0}; ///< 1-based segment index; @c 0 when @ref is_reassembled_concat
    std::optional<std::uint8_t> relative_validity_period{}; ///< TP-VP; absent means no TP-VP
    bool request_status_report{false}; ///< TP-SRR; request SMS-STATUS-REPORT on submit
    bool is_status_report{false}; ///< True when this is an SMS-STATUS-REPORT
    std::uint8_t message_reference{0}; ///< TP-MR in a status report
    std::uint8_t tp_status{0}; ///< TP-Status in a status report
    std::string discharge_time; ///< TP-DT in a status report (serialized semi-octets)

    /**
     * @brief True when this message is a full join of concat segments
     *        (@ref is_concatenated and @ref concat_seq == 0).
     * @return True when this message is a full join of concat segments.
     */
    [[nodiscard]] bool is_reassembled_concat() const noexcept
    {
        return is_concatenated && concat_seq == 0 && concat_total > 0;
    }
};

/**
 * @brief Accumulator for fragmented modem replies.
 */
struct ResponseBuffer {
    std::string data; ///< Raw bytes received so far
};

} // namespace comettextel

namespace std {
template <>
struct is_error_code_enum<comettextel::Errc> : true_type {};
} // namespace std
