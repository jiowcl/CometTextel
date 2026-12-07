/**
 * @file c_api.cpp
 * @brief C ABI implementation wrapping the C++ CometTextel API.
 *
 * @author Ji-Feng Tsai (Jiowcl)
 * @email jiowcl@gmail.com
 * @copyright Copyright (c) 2026 Jiowcl. All rights reserved.
 */

#include "comettextel/c_api.h"

#include "comettextel/modem.hpp"
#include "comettextel/modem_profile.hpp"
#include "comettextel/pdu.hpp"

#include <chrono>
#include <cstring>
#include <new>
#include <string>
#include <vector>

struct ct_modem {
    comettextel::GsmModem impl;
};

namespace {

/**
 * @brief Map a CometTextel error code to a C API error code.
 * @param ec The CometTextel error code.
 * @return The C API error code.
 */
[[nodiscard]] int map_error(const std::error_code& ec)
{
    if (!ec) {
        return CT_OK;
    }

    if (ec.category() != comettextel::error_category()) {
        return CT_ERR_UNKNOWN;
    }

    switch (static_cast<comettextel::Errc>(ec.value())) {
    case comettextel::Errc::Ok:
        return CT_OK;
    case comettextel::Errc::InvalidArgument:
        return CT_ERR_INVALID_ARGUMENT;
    case comettextel::Errc::NotOpen:
        return CT_ERR_NOT_OPEN;
    case comettextel::Errc::AlreadyOpen:
        return CT_ERR_ALREADY_OPEN;
    case comettextel::Errc::IoFailure:
        return CT_ERR_IO;
    case comettextel::Errc::Timeout:
        return CT_ERR_TIMEOUT;
    case comettextel::Errc::ModemRejected:
        return CT_ERR_MODEM_REJECTED;
    case comettextel::Errc::EncodeFailure:
        return CT_ERR_ENCODE;
    case comettextel::Errc::DecodeFailure:
        return CT_ERR_DECODE;
    case comettextel::Errc::Unsupported:
        return CT_ERR_UNSUPPORTED;
    }
    return CT_ERR_UNKNOWN;
}

/**
 * @brief Map a C API data coding scheme to a CometTextel data coding scheme.
 * @param dcs The C API data coding scheme.
 * @return The CometTextel data coding scheme.
 */
[[nodiscard]] comettextel::DataCoding map_dcs(int dcs)
{
    switch (dcs) {
    case CT_DCS_GSM7:
        return comettextel::DataCoding::Gsm7Bit;
    case CT_DCS_8BIT:
        return comettextel::DataCoding::EightBit;
    case CT_DCS_UCS2:
    default:
        return comettextel::DataCoding::Ucs2;
    }
}

/**
 * @brief Apply submit options to a CometTextel message.
 * @param message The CometTextel message.
 * @param relative_validity_period The relative validity period.
 * @param request_status_report The request status report.
 * @return True if the options were applied successfully, false otherwise.
 */
[[nodiscard]] bool apply_submit_options(comettextel::Message& message,
                                        int relative_validity_period,
                                        int request_status_report)
{
    if (relative_validity_period < -1 || relative_validity_period > 255) {
        return false;
    }

    message.relative_validity_period =
        relative_validity_period < 0
            ? std::nullopt
            : std::optional<std::uint8_t>{
                  static_cast<std::uint8_t>(relative_validity_period)};
    message.request_status_report = request_status_report != 0;

    return true;
}

/**
 * @brief Copy a string to a buffer.
 * @param dest The destination buffer.
 * @param dest_cap The destination buffer capacity.
 * @param src The source string.
 */
void copy_field(char* dest, std::size_t dest_cap, std::string_view src)
{
    if (dest == nullptr || dest_cap == 0) {
        return;
    }

    const std::size_t n = src.size() < (dest_cap - 1) ? src.size() : (dest_cap - 1);

    if (n > 0) {
        std::memcpy(dest, src.data(), n);
    }

    dest[n] = '\0';
}

/**
 * @brief Fill a C API message struct with a CometTextel message.
 * @param out The destination message struct.
 * @param msg The CometTextel message.
 */
void fill_message(ct_message* out, const comettextel::Message& msg)
{
    if (out == nullptr) {
        return;
    }

    std::memset(out, 0, sizeof(*out));
    out->index = msg.index;
    out->dcs = static_cast<int32_t>(msg.coding);
    out->has_udh = msg.has_udh ? 1 : 0;
    out->is_concatenated = msg.is_concatenated ? 1 : 0;
    out->concat_ref = static_cast<int32_t>(msg.concat_ref);
    out->concat_total = static_cast<int32_t>(msg.concat_total);
    out->concat_seq = static_cast<int32_t>(msg.concat_seq);

    copy_field(out->service_center, sizeof(out->service_center), msg.service_center);
    copy_field(out->peer_address, sizeof(out->peer_address), msg.peer_address);
    copy_field(out->service_timestamp, sizeof(out->service_timestamp), msg.service_timestamp);
    copy_field(out->user_data, sizeof(out->user_data), msg.user_data);
}

/**
 * @brief Fill a C API status report struct with a CometTextel message.
 * @param out The destination status report struct.
 * @param report The CometTextel message.
 */
void fill_status_report(ct_status_report* out, const comettextel::Message& report)
{
    if (out == nullptr) {
        return;
    }

    std::memset(out, 0, sizeof(*out));
    out->message_reference = static_cast<int32_t>(report.message_reference);
    out->tp_status = static_cast<int32_t>(report.tp_status);
    copy_field(out->recipient_address,
               sizeof(out->recipient_address),
               report.peer_address);
    copy_field(out->service_timestamp,
               sizeof(out->service_timestamp),
               report.service_timestamp);
    copy_field(out->discharge_time,
               sizeof(out->discharge_time),
               report.discharge_time);
}

/**
 * @brief Map a C API modem profile to a C++ modem profile.
 * @param profile The C API modem profile.
 * @param out The C++ modem profile.
 * @return True if the profile is valid, false otherwise.
 */
[[nodiscard]] bool map_modem_profile(const int profile, comettextel::ModemProfileId& out)
{
    switch (profile) {
    case CT_MODEM_PROFILE_GENERIC:
        out = comettextel::ModemProfileId::Generic;
        return true;
    case CT_MODEM_PROFILE_SIMCOM:
        out = comettextel::ModemProfileId::Simcom;
        return true;
    case CT_MODEM_PROFILE_QUECTEL:
        out = comettextel::ModemProfileId::Quectel;
        return true;
    case CT_MODEM_PROFILE_AUTO:
        out = comettextel::ModemProfileId::Auto;
        return true;
    default:
        return false;
    }
}

/**
 * @brief Map a CometTextel modem profile to a C API modem profile.
 * @param id The CometTextel modem profile.
 * @return The C API modem profile.
 */
[[nodiscard]] int modem_profile_to_ct(const comettextel::ModemProfileId id)
{
    switch (id) {
    case comettextel::ModemProfileId::Generic:
        return CT_MODEM_PROFILE_GENERIC;
    case comettextel::ModemProfileId::Simcom:
        return CT_MODEM_PROFILE_SIMCOM;
    case comettextel::ModemProfileId::Quectel:
        return CT_MODEM_PROFILE_QUECTEL;
    case comettextel::ModemProfileId::Auto:
        return CT_MODEM_PROFILE_AUTO;
    }
    return CT_MODEM_PROFILE_GENERIC;
}

} // namespace

extern "C" {

/**
 * @brief Get the native C ABI feature version.
 * @return The native C ABI feature version.
 */
int ct_api_version(void)
{
    return CT_API_VERSION;
}

/**
 * @brief Get the string representation of a C API status code.
 * @param status The C API status code.
 * @return The string representation of the status code.
 */
const char* ct_status_string(int status)
{
    switch (status) {
    case CT_OK:
        return "success";
    case CT_ERR_INVALID_ARGUMENT:
        return "invalid argument";
    case CT_ERR_NOT_OPEN:
        return "serial port is not open";
    case CT_ERR_ALREADY_OPEN:
        return "serial port is already open";
    case CT_ERR_IO:
        return "I/O failure";
    case CT_ERR_TIMEOUT:
        return "operation timed out";
    case CT_ERR_MODEM_REJECTED:
        return "modem rejected the command";
    case CT_ERR_ENCODE:
        return "PDU encode failure";
    case CT_ERR_DECODE:
        return "PDU decode failure";
    case CT_ERR_UNSUPPORTED:
        return "unsupported operation";
    default:
        return "unknown error";
    }
}

/**
 * @brief Create a new C API modem object.
 * @return The new modem object.
 */
ct_modem* ct_modem_create(void)
{
    try {
        return new ct_modem{};
    } catch (...) {
        return nullptr;
    }
}

/**
 * @brief Destroy a C API modem object.
 * @param modem The modem object to destroy.
 */
void ct_modem_destroy(ct_modem* modem)
{
    delete modem;
}

/**
 * @brief Set the modem profile.
 * @param modem The modem object.
 * @param profile The modem profile.
 * @return The C API status code.
 */
int ct_modem_set_profile(ct_modem* modem, const int profile)
{
    if (modem == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    if (modem->impl.port().is_open()) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::ModemProfileId mapped{};
    if (!map_modem_profile(profile, mapped)) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    modem->impl.set_modem_profile(mapped);
    return CT_OK;
}

/**
 * @brief Get the modem profile.
 * @param modem The modem object.
 * @param out_profile The destination modem profile.
 * @return The C API status code.
 */
int ct_modem_get_profile(ct_modem* modem, int* out_profile)
{
    if (modem == nullptr || out_profile == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    *out_profile = modem_profile_to_ct(modem->impl.modem_profile());
    return CT_OK;
}

/**
 * @brief Get the resolved modem profile.
 * @param modem The modem object.
 * @param out_profile The destination resolved modem profile.
 * @return The C API status code.
 */
int ct_modem_get_resolved_profile(ct_modem* modem, int* out_profile)
{
    if (modem == nullptr || out_profile == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    *out_profile = modem_profile_to_ct(modem->impl.resolved_modem_profile());
    return CT_OK;
}

/**
 * @brief Get the modem identity.
 * @param modem The modem object.
 * @param manufacturer The destination manufacturer buffer.
 * @param manufacturer_cap The destination manufacturer buffer capacity.
 * @param model The destination model buffer.
 * @param model_cap The destination model buffer capacity.
 * @return The C API status code.
 */
int ct_modem_get_identity(ct_modem* modem,
                          char* manufacturer,
                          const int manufacturer_cap,
                          char* model,
                          const int model_cap)
{
    if (modem == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    copy_field(manufacturer, static_cast<std::size_t>(manufacturer_cap > 0 ? manufacturer_cap : 0),
               modem->impl.modem_manufacturer());
    copy_field(model, static_cast<std::size_t>(model_cap > 0 ? model_cap : 0), modem->impl.modem_model());
    return CT_OK;
}

/**
 * @brief Open a serial port and initialize the modem.
 * @param modem The modem object.
 * @param port The serial port to open.
 * @param baud_rate The baud rate to use.
 * @return The C API status code.
 */
int ct_modem_open(ct_modem* modem, const char* port, uint32_t baud_rate)
{
    if (modem == nullptr || port == nullptr || port[0] == '\0') {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::SerialConfig config;
    config.baud_rate = baud_rate == 0 ? 115200U : baud_rate;

    return map_error(modem->impl.open_and_init(port, config));
}

/**
 * @brief Send a message using the modem.
 * @param modem The modem object.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_send(ct_modem* modem,
                  const char* smsc,
                  const char* destination,
                  const char* text,
                  int dcs,
                  int timeout_ms)
{
    return ct_modem_send_ex(
        modem, smsc, destination, text, dcs, -1, 0, timeout_ms);
}

/**
 * @brief Send a message using the modem with explicit relative TP-VP and TP-SRR options.
 * @param modem The modem object.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param relative_validity_period The relative validity period.
 * @param request_status_report The request status report.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_send_ex(ct_modem* modem,
                     const char* smsc,
                     const char* destination,
                     const char* text,
                     int dcs,
                     int relative_validity_period,
                     int request_status_report,
                     int timeout_ms)
{
    if (modem == nullptr || destination == nullptr || text == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message message;
    message.service_center = smsc != nullptr ? smsc : "";
    message.peer_address = destination;
    message.user_data = text;
    message.coding = map_dcs(dcs);

    if (!apply_submit_options(message, relative_validity_period, request_status_report)) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 10000);
    return map_error(modem->impl.send_message(message, nullptr, timeout));
}

/**
 * @brief List messages from the modem.
 * @param modem The modem object.
 * @param out The destination message list.
 * @param max_count The maximum number of messages to list.
 * @param out_count The number of messages listed.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_list(ct_modem* modem,
                  ct_message* out,
                  int max_count,
                  int* out_count,
                  int timeout_ms)
{
    if (modem == nullptr || out == nullptr || max_count <= 0 || out_count == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    *out_count = 0;
    
    if (const auto ec = modem->impl.request_message_list(); ec) {
        return map_error(ec);
    }

    comettextel::ResponseBuffer buffer;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 8000);

    if (const auto ec = modem->impl.wait_until_ok(buffer, timeout); ec) {
        return map_error(ec);
    }

    const auto messages = comettextel::GsmModem::parse_message_list(buffer);
    const int n = static_cast<int>(messages.size()) < max_count
                      ? static_cast<int>(messages.size())
                      : max_count;
    for (int i = 0; i < n; ++i) {
        fill_message(&out[i], messages[static_cast<std::size_t>(i)]);
    }

    *out_count = n;

    return CT_OK;
}

/**
 * @brief Delete a message from the modem.
 * @param modem The modem object.
 * @param index The index of the message to delete.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_poll_status_report(ct_modem* modem,
                                ct_status_report* out,
                                int timeout_ms)
{
    if (modem == nullptr || out == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message report;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 0);

    if (const auto ec = modem->impl.poll_status_report(report, timeout); ec) {
        return map_error(ec);
    }

    fill_status_report(out, report);

    return CT_OK;
}

/**
 * @brief Poll one inbound storage indication (@c +CMTI / @c +CDSI).
 * @param modem The modem object.
 * @param out Receives the indication.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_poll_inbound_indication(ct_modem* modem,
                                     ct_inbound_indication* out,
                                     int timeout_ms)
{
    if (modem == nullptr || out == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::InboundIndication indication;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 0);

    if (const auto ec = modem->impl.poll_inbound_indication(indication, timeout); ec) {
        return map_error(ec);
    }

    std::memset(out, 0, sizeof(*out));
    out->kind = static_cast<int32_t>(indication.kind);
    out->index = indication.index;
    copy_field(out->memory, sizeof(out->memory), indication.memory);

    return CT_OK;
}

/**
 * @brief Poll one mobile-terminated @c +CMT message.
 * @param modem The modem object.
 * @param out Receives the decoded message.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_poll_mt_message(ct_modem* modem, ct_message* out, int timeout_ms)
{
    if (modem == nullptr || out == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message message;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 0);

    if (const auto ec = modem->impl.poll_mt_message(message, timeout); ec) {
        return map_error(ec);
    }

    fill_message(out, message);

    return CT_OK;
}

/**
 * @brief Run an AT command on the modem.
 * @param modem The modem object.
 * @param command The AT command to run.
 * @param out_response The destination response buffer.
 * @param out_response_cap The destination response buffer capacity.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_run_at_command(ct_modem* modem,
                            const char* command,
                            char* out_response,
                            int out_response_cap,
                            int timeout_ms)
{
    if (modem == nullptr || command == nullptr || out_response == nullptr || out_response_cap <= 0) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    out_response[0] = '\0';

    comettextel::ResponseBuffer buffer;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 3000);
    const auto ec = modem->impl.run_at_command(command, buffer, timeout);

    const std::size_t max_copy =
        static_cast<std::size_t>(out_response_cap > 0 ? out_response_cap - 1 : 0);
    const std::size_t copy_len = std::min(buffer.data.size(), max_copy);
    if (copy_len > 0) {
        std::memcpy(out_response, buffer.data.data(), copy_len);
    }
    out_response[copy_len] = '\0';

    return map_error(ec);
}

/**
 * @brief Delete a message from the modem.
 * @param modem The modem object.
 * @param index The index of the message to delete.
 * @param timeout_ms The timeout in milliseconds.
 * @return The C API status code.
 */
int ct_modem_delete(ct_modem* modem, int index, int timeout_ms)
{
    if (modem == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    if (const auto ec = modem->impl.delete_message(index); ec) {
        return map_error(ec);
    }

    comettextel::ResponseBuffer buffer;
    const auto timeout = std::chrono::milliseconds(timeout_ms > 0 ? timeout_ms : 5000);

    return map_error(modem->impl.wait_until_ok(buffer, timeout));
}

/**
 * @brief Encode a PDU submit message.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param out_hex The destination PDU hex string.
 * @param out_hex_cap The destination PDU hex string capacity.
 * @return The C API status code.
 */
int ct_pdu_encode_submit(const char* smsc,
                         const char* destination,
                         const char* text,
                         int dcs,
                         char* out_hex,
                         size_t out_hex_cap)
{
    return ct_pdu_encode_submit_ex(
        smsc, destination, text, dcs, -1, 0, out_hex, out_hex_cap);
}

/**
 * @brief Encode a PDU submit message with explicit relative TP-VP and TP-SRR options.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param relative_validity_period The relative validity period.
 * @param request_status_report The request status report.
 * @param out_hex The destination PDU hex string.
 * @param out_hex_cap The destination PDU hex string capacity.
 * @return The C API status code.
 */
int ct_pdu_encode_submit_ex(const char* smsc,
                            const char* destination,
                            const char* text,
                            int dcs,
                            int relative_validity_period,
                            int request_status_report,
                            char* out_hex,
                            size_t out_hex_cap)
{
    if (destination == nullptr || text == nullptr || out_hex == nullptr || out_hex_cap == 0) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message message;
    message.service_center = smsc != nullptr ? smsc : "";
    message.peer_address = destination;
    message.user_data = text;
    message.coding = map_dcs(dcs);

    if (!apply_submit_options(message, relative_validity_period, request_status_report)) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    std::string hex;

    if (const auto ec = comettextel::PduCodec::encode(message, hex); ec) {
        return map_error(ec);
    }

    if (hex.size() + 1 > out_hex_cap) {
        return CT_ERR_ENCODE;
    }

    std::memcpy(out_hex, hex.c_str(), hex.size() + 1);

    return CT_OK;
}

/**
 * @brief Encode one or more submit PDUs (newline-separated hex). Auto-splits with concat UDH.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param out_hex The destination PDU hex string.
 * @param out_hex_cap The destination PDU hex string capacity.
 * @param out_count The number of PDU hex strings encoded.
 * @return The C API status code.
 */
int ct_pdu_encode_submit_segments(const char* smsc,
                                  const char* destination,
                                  const char* text,
                                  int dcs,
                                  char* out_hex,
                                  size_t out_hex_cap,
                                  int* out_count)
{
    return ct_pdu_encode_submit_segments_ex(
        smsc, destination, text, dcs, -1, 0, out_hex, out_hex_cap, out_count);
}

/**
 * @brief Encode one or more submit PDUs (newline-separated hex) with explicit relative TP-VP and TP-SRR options.
 * @param smsc The service center address.
 * @param destination The destination address.
 * @param text The message text.
 * @param dcs The data coding scheme.
 * @param relative_validity_period The relative validity period.
 * @param request_status_report The request status report.
 * @param out_hex The destination PDU hex string.
 * @param out_hex_cap The destination PDU hex string capacity.
 * @param out_count The number of PDU hex strings encoded.
 * @return The C API status code.
 */
int ct_pdu_encode_submit_segments_ex(const char* smsc,
                                     const char* destination,
                                     const char* text,
                                     int dcs,
                                     int relative_validity_period,
                                     int request_status_report,
                                     char* out_hex,
                                     size_t out_hex_cap,
                                     int* out_count)
{
    if (destination == nullptr || text == nullptr || out_hex == nullptr || out_hex_cap == 0 ||
        out_count == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    *out_count = 0;
    comettextel::Message message;
    message.service_center = smsc != nullptr ? smsc : "";
    message.peer_address = destination;
    message.user_data = text;
    message.coding = map_dcs(dcs);

    if (!apply_submit_options(message, relative_validity_period, request_status_report)) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    std::vector<std::string> hexes;

    if (const auto ec = comettextel::PduCodec::encode_segments(message, hexes); ec) {
        return map_error(ec);
    }

    std::string joined;

    for (std::size_t i = 0; i < hexes.size(); ++i) {
        if (i != 0) {
            joined.push_back('\n');
        }
        joined += hexes[i];
    }

    if (joined.size() + 1 > out_hex_cap) {
        return CT_ERR_ENCODE;
    }

    std::memcpy(out_hex, joined.c_str(), joined.size() + 1);
    *out_count = static_cast<int>(hexes.size());
    
    return CT_OK;
}

/**
 * @brief Decode a PDU message.
 * @param pdu_hex The PDU hex string.
 * @param out The destination message struct.
 * @return The C API status code.
 */
int ct_pdu_decode(const char* pdu_hex, ct_message* out)
{
    if (pdu_hex == nullptr || out == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message message;

    if (const auto ec = comettextel::PduCodec::decode(pdu_hex, message); ec) {
        return map_error(ec);
    }

    fill_message(out, message);
    
    return CT_OK;
}

/**
 * @brief Decode an SMS-STATUS-REPORT PDU.
 * @param pdu_hex The SMS-STATUS-REPORT PDU hex string.
 * @param out The destination status report struct.
 * @return The C API status code.
 */
int ct_pdu_decode_status_report(const char* pdu_hex, ct_status_report* out)
{
    if (pdu_hex == nullptr || out == nullptr) {
        return CT_ERR_INVALID_ARGUMENT;
    }

    comettextel::Message report;

    if (const auto ec = comettextel::PduCodec::decode(pdu_hex, report); ec) {
        return map_error(ec);
    }

    if (!report.is_status_report) {
        return CT_ERR_DECODE;
    }

    fill_status_report(out, report);

    return CT_OK;
}

} // extern "C"
