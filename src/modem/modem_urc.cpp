/**
 * @file modem_urc.cpp
 * @brief Modem URC demux, CNMI setup, and inbound / status-report queues.
 *
 * @author Ji-Feng Tsai (Jiowcl)
 * @copyright Copyright (c) 2026 Jiowcl. All rights reserved.
 */

#include "comettextel/modem.hpp"
#include "comettextel/pdu.hpp"

#include "modem/detail/profile.hpp"
#include "modem/detail/urc.hpp"

#include <cctype>
#include <chrono>
#include <deque>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace comettextel {
namespace {

/**
 * @brief Checks if a string is at the start of a line.
 * @param text The string to check.
 * @param index The index to check.
 * @return True if the string is at the start of a line, false otherwise.
 */
[[nodiscard]] bool is_line_start(std::string_view text, std::size_t index)
{
    if (index == 0) {
        return true;
    }
    const char prev = text[index - 1];
    return prev == '\n' || prev == '\r';
}

/**
 * @brief Finds the first occurrence of a URC tag in a string.
 * @param text The string to search.
 * @param tag The URC tag to find.
 * @return The index of the first occurrence of the URC tag, or npos if not found.
 */
[[nodiscard]] std::size_t find_urc_tag(std::string_view text, std::string_view tag)
{
    std::size_t pos = 0;
    while ((pos = text.find(tag, pos)) != std::string_view::npos) {
        if (is_line_start(text, pos)) {
            return pos;
        }
        ++pos;
    }
    return std::string_view::npos;
}

/**
 * @brief Skips spaces in a string.
 * @param text The string to skip spaces in.
 * @param index The index to skip spaces from.
 * @return The index after the spaces.
 */
[[nodiscard]] std::size_t skip_spaces(std::string_view text, std::size_t index)
{
    while (index < text.size() && (text[index] == ' ' || text[index] == '\t')) {
        ++index;
    }
    return index;
}

/**
 * @brief Erases a range of characters from a string.
 * @param stream The string to erase from.
 * @param begin The index to erase from.
 * @param end The index to erase to.
 */
void erase_through(std::string& stream, std::size_t begin, std::size_t end)
{
    if (begin > end || end > stream.size()) {
        return;
    }
    stream.erase(begin, end - begin);
}

/**
 * @brief Erases a single line from a string.
 * @param stream The string to erase from.
 * @param begin The index to erase from.
 * @return True if the line was erased, false otherwise.
 */
[[nodiscard]] bool erase_single_line(std::string& stream, std::size_t begin)
{
    const std::size_t nl = stream.find("\r\n", begin);
    if (nl == std::string::npos) {
        return false;
    }
    erase_through(stream, begin, nl + 2);
    return true;
}

/**
 * @brief Decode mode for length-prefixed PDU URCs (@c +CDS / @c +CMT).
 */
enum class LengthUrcKind {
    StatusReport, ///< Prefer SMS-STATUS-REPORT into status_reports
    MtMessage     ///< Prefer mobile-terminated PDUs into mt_messages
};

/**
 * @brief Erases a length-prefixed PDU URC and optionally decodes the PDU.
 * @param stream The string to erase from.
 * @param begin The index to erase from.
 * @param tag The URC tag to erase.
 * @param kind Whether the PDU is treated as a status report or MT message.
 * @param out Demux destination.
 * @return 1 erased; 0 incomplete (leave fragment); -1 malformed header.
 */
[[nodiscard]] int erase_length_urc(std::string& stream,
                                   std::size_t begin,
                                   std::string_view tag,
                                   LengthUrcKind kind,
                                   detail::modem::urc::DemuxOutput* out)
{
    std::size_t cursor = skip_spaces(stream, begin + tag.size());
    // Accept optional alpha field: +CMT: ,24  or  +CMT: "ME",24
    if (cursor < stream.size() && stream[cursor] == ',') {
        cursor = skip_spaces(stream, cursor + 1);
    } else if (cursor < stream.size() &&
               (stream[cursor] == '"' || std::isalpha(static_cast<unsigned char>(stream[cursor])))) {
        if (stream[cursor] == '"') {
            const std::size_t close = stream.find('"', cursor + 1);
            if (close == std::string::npos) {
                return 0;
            }
            cursor = close + 1;
        } else {
            while (cursor < stream.size() &&
                   std::isalnum(static_cast<unsigned char>(stream[cursor]))) {
                ++cursor;
            }
        }
        cursor = skip_spaces(stream, cursor);
        if (cursor < stream.size() && stream[cursor] == ',') {
            cursor = skip_spaces(stream, cursor + 1);
        }
    }

    if (cursor >= stream.size() || !std::isdigit(static_cast<unsigned char>(stream[cursor]))) {
        return -1;
    }

    const std::size_t header_nl = stream.find("\r\n", cursor);
    if (header_nl == std::string::npos) {
        return 0;
    }

    const std::size_t pdu_begin = header_nl + 2;
    const std::size_t pdu_nl = stream.find("\r\n", pdu_begin);
    if (pdu_nl == std::string::npos) {
        return 0;
    }

    if (out != nullptr) {
        const std::string_view pdu{stream.data() + pdu_begin, pdu_nl - pdu_begin};
        Message decoded;
        if (!PduCodec::decode(pdu, decoded)) {
            // Route by decoded TPDU type; @p kind only selects the expected URC family.
            (void)kind;
            if (decoded.is_status_report) {
                out->status_reports.push_back(std::move(decoded));
            } else {
                out->mt_messages.push_back(std::move(decoded));
            }
        }
    }

    erase_through(stream, begin, pdu_nl + 2);
    return 1;
}

/**
 * @brief Parses a single-line @c +CMTI / @c +CDSI indication.
 * @param line Full URC line without trailing @c \\r\\n.
 * @param tag Tag including trailing colon, for example @c "+CMTI:".
 * @param kind Indication kind to assign on success.
 * @param out Receives the parsed indication.
 * @return True when memory name and index were parsed.
 */
[[nodiscard]] bool parse_indication_line(std::string_view line,
                                         std::string_view tag,
                                         InboundIndicationKind kind,
                                         InboundIndication& out)
{
    if (!line.starts_with(tag)) {
        return false;
    }

    std::size_t cursor = skip_spaces(line, tag.size());
    std::string memory;

    if (cursor < line.size() && line[cursor] == '"') {
        const std::size_t close = line.find('"', cursor + 1);
        if (close == std::string_view::npos) {
            return false;
        }
        memory.assign(line.data() + cursor + 1, close - cursor - 1);
        cursor = close + 1;
    } else {
        const std::size_t start = cursor;
        while (cursor < line.size() &&
               std::isalnum(static_cast<unsigned char>(line[cursor]))) {
            ++cursor;
        }
        if (cursor == start) {
            return false;
        }
        memory.assign(line.data() + start, cursor - start);
    }

    cursor = skip_spaces(line, cursor);
    if (cursor >= line.size() || line[cursor] != ',') {
        return false;
    }
    cursor = skip_spaces(line, cursor + 1);
    if (cursor >= line.size() || !std::isdigit(static_cast<unsigned char>(line[cursor]))) {
        return false;
    }

    int index = 0;
    while (cursor < line.size() && std::isdigit(static_cast<unsigned char>(line[cursor]))) {
        index = index * 10 + (line[cursor] - '0');
        if (index > 32767) {
            return false;
        }
        ++cursor;
    }

    out.kind = kind;
    out.memory = std::move(memory);
    out.index = static_cast<std::int16_t>(index);
    return true;
}

/**
 * @brief Erases and parses a single-line indication URC.
 * @return 1 erased; 0 incomplete; -1 malformed (erase line when complete).
 */
[[nodiscard]] int erase_indication_urc(std::string& stream,
                                       std::size_t begin,
                                       std::string_view tag,
                                       InboundIndicationKind kind,
                                       detail::modem::urc::DemuxOutput* out)
{
    const std::size_t nl = stream.find("\r\n", begin);
    if (nl == std::string::npos) {
        return 0;
    }

    const std::string_view line{stream.data() + begin, nl - begin};
    InboundIndication indication;
    if (out != nullptr && parse_indication_line(line, tag, kind, indication)) {
        out->indications.push_back(std::move(indication));
    }

    erase_through(stream, begin, nl + 2);
    return 1;
}

} // namespace

namespace detail::modem::urc {

/**
 * @brief Demuxes URCs from a string into typed output queues.
 * @param stream The string to demux.
 * @param out The demux destination.
 */
void demux(std::string& stream, DemuxOutput& out)
{
    for (;;) {
        const std::size_t cds = find_urc_tag(stream, "+CDS:");
        const std::size_t cmt = find_urc_tag(stream, "+CMT:");
        const std::size_t cmti = find_urc_tag(stream, "+CMTI:");
        const std::size_t cdsi = find_urc_tag(stream, "+CDSI:");

        std::size_t begin = std::string::npos;
        enum class Kind { Cds, Cmt, Cmti, Cdsi } kind = Kind::Cmti;
        if (cds != std::string::npos) {
            begin = cds;
            kind = Kind::Cds;
        }
        if (cmt != std::string::npos && (begin == std::string::npos || cmt < begin)) {
            begin = cmt;
            kind = Kind::Cmt;
        }
        if (cmti != std::string::npos && (begin == std::string::npos || cmti < begin)) {
            begin = cmti;
            kind = Kind::Cmti;
        }
        if (cdsi != std::string::npos && (begin == std::string::npos || cdsi < begin)) {
            begin = cdsi;
            kind = Kind::Cdsi;
        }

        if (begin == std::string::npos) {
            return;
        }

        if (kind == Kind::Cds) {
            const int rc =
                erase_length_urc(stream, begin, "+CDS:", LengthUrcKind::StatusReport, &out);
            if (rc == 0) {
                return;
            }
            if (rc < 0 && !erase_single_line(stream, begin)) {
                return;
            }
            continue;
        }

        if (kind == Kind::Cmt) {
            const int rc =
                erase_length_urc(stream, begin, "+CMT:", LengthUrcKind::MtMessage, &out);
            if (rc == 0) {
                return;
            }
            if (rc < 0 && !erase_single_line(stream, begin)) {
                return;
            }
            continue;
        }

        const auto indication_kind = (kind == Kind::Cdsi)
                                         ? InboundIndicationKind::StatusReportStored
                                         : InboundIndicationKind::MessageStored;
        const std::string_view tag = (kind == Kind::Cdsi) ? "+CDSI:" : "+CMTI:";
        const int rc = erase_indication_urc(stream, begin, tag, indication_kind, &out);
        if (rc == 0) {
            return;
        }
    }
}

} // namespace detail::modem::urc

/**
 * @brief Demuxes URCs from a string into a full output record.
 * @param stream The string to demux.
 * @param out The demux destination.
 */
void GsmModem::demux_urcs(std::string& stream, UrcDemuxOutput& out)
{
    detail::modem::urc::DemuxOutput internal;
    detail::modem::urc::demux(stream, internal);
    out.status_reports = std::move(internal.status_reports);
    out.mt_messages = std::move(internal.mt_messages);
    out.indications = std::move(internal.indications);
}

/**
 * @brief Demuxes URCs from a string (status-report convenience overload).
 * @param stream The string to demux.
 * @param out_status_reports The vector to store the status reports in.
 */
void GsmModem::demux_urcs(std::string& stream, std::vector<Message>& out_status_reports)
{
    UrcDemuxOutput full;
    demux_urcs(stream, full);
    out_status_reports = std::move(full.status_reports);
}

/**
 * @brief Demuxes URCs from a buffer into the modem poll queues.
 * @param buffer The buffer to demux.
 */
void GsmModem::demux_into_queue(ResponseBuffer& buffer)
{
    UrcDemuxOutput batch;
    demux_urcs(buffer.data, batch);
    for (Message& report : batch.status_reports) {
        status_reports_.push_back(std::move(report));
    }
    for (Message& message : batch.mt_messages) {
        mt_messages_.push_back(std::move(message));
    }
    for (InboundIndication& indication : batch.indications) {
        inbound_indications_.push_back(std::move(indication));
    }
}

/**
 * @brief Configures the status report URC.
 */
void GsmModem::configure_status_report_urc()
{
    const auto& profile = detail::modem::profile_for(resolved_profile_id_);

    for (std::size_t i = 0; i < profile.cnmi_command_count; ++i) {
        ResponseBuffer buffer;
        const char* cmd = profile.cnmi_commands[i];
        if (write_string(cmd)) {
            continue;
        }
        buffer.data.clear();
        if (!wait_until_ok_unlocked(buffer, std::chrono::seconds(2), std::chrono::milliseconds(50))) {
            return;
        }
    }
}

/**
 * @brief Shared drain / wait helper for poll_* queue APIs.
 * @tparam Item Queued value type.
 * @param queue Source deque (caller holds @ref mutex_).
 * @param out Receives the front item on success.
 * @param timeout Wait budget after an initial drain; @c 0 is non-blocking.
 * @return Empty on success; @ref Errc::Timeout / @ref Errc::NotOpen otherwise.
 */
template <typename Item>
std::error_code GsmModem::poll_queue_item_unlocked(std::deque<Item>& queue,
                                                   Item& out,
                                                   std::chrono::milliseconds timeout)
{
    if (!port_->is_open()) {
        return make_error_code(Errc::NotOpen);
    }

    auto try_pop = [&]() -> bool {
        if (queue.empty()) {
            return false;
        }
        out = std::move(queue.front());
        queue.pop_front();
        return true;
    };

    if (try_pop()) {
        return {};
    }

    ResponseBuffer drain;
    (void)poll_response_unlocked(drain);
    if (try_pop()) {
        return {};
    }

    if (timeout.count() <= 0) {
        return make_error_code(Errc::Timeout);
    }

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        drain.data.clear();
        (void)poll_response_unlocked(drain);
        if (try_pop()) {
            return {};
        }
    }

    return make_error_code(Errc::Timeout);
}

/**
 * @brief Polls one mobile-terminated message.
 * @param queue The queue to poll.
 * @param out Receives the message.
 * @param timeout The timeout duration.
 * @return The error code.
 */
template std::error_code GsmModem::poll_queue_item_unlocked<Message>(
    std::deque<Message>&,
    Message&,
    std::chrono::milliseconds);

/**
 * @brief Polls one inbound indication.
 * @param queue The queue to poll.
 * @param out Receives the indication.
 * @param timeout The timeout duration.
 * @return The error code.
 */
template std::error_code GsmModem::poll_queue_item_unlocked<InboundIndication>(
    std::deque<InboundIndication>&,
    InboundIndication&,
    std::chrono::milliseconds);

/**
 * @brief Polls a status report.
 * @param out The message to store the status report in.
 * @param timeout The timeout duration.
 * @return The error code.
 */
std::error_code GsmModem::poll_status_report(Message& out, std::chrono::milliseconds timeout)
{
    std::lock_guard lock(mutex_);
    return poll_queue_item_unlocked(status_reports_, out, timeout);
}

/**
 * @brief Gets the number of pending status reports.
 * @return The number of pending status reports.
 */
std::size_t GsmModem::pending_status_reports() const
{
    std::lock_guard lock(mutex_);
    return status_reports_.size();
}

/**
 * @brief Polls one inbound storage indication (@c +CMTI / @c +CDSI).
 * @param out Receives the indication.
 * @param timeout The timeout duration.
 * @return The error code.
 */
std::error_code GsmModem::poll_inbound_indication(InboundIndication& out,
                                                  std::chrono::milliseconds timeout)
{
    std::lock_guard lock(mutex_);
    return poll_queue_item_unlocked(inbound_indications_, out, timeout);
}

/**
 * @brief Gets the number of pending inbound indications.
 * @return The number of pending inbound indications.
 */
std::size_t GsmModem::pending_inbound_indications() const
{
    std::lock_guard lock(mutex_);
    return inbound_indications_.size();
}

/**
 * @brief Polls one mobile-terminated @c +CMT message.
 * @param out Receives the decoded message.
 * @param timeout The timeout duration.
 * @return The error code.
 */
std::error_code GsmModem::poll_mt_message(Message& out, std::chrono::milliseconds timeout)
{
    std::lock_guard lock(mutex_);
    return poll_queue_item_unlocked(mt_messages_, out, timeout);
}

/**
 * @brief Gets the number of pending @c +CMT messages.
 * @return The number of pending MT messages.
 */
std::size_t GsmModem::pending_mt_messages() const
{
    std::lock_guard lock(mutex_);
    return mt_messages_.size();
}

} // namespace comettextel
