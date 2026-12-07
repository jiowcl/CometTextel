/**
 * @file urc.hpp
 * @brief Unsolicited result code demultiplexing (internal).
 *
 * @author Ji-Feng Tsai (Jiowcl)
 * @copyright Copyright (c) 2026 Jiowcl. All rights reserved.
 */

#pragma once

#include "comettextel/types.hpp"

#include <string>
#include <vector>

namespace comettextel::detail::modem::urc {

/**
 * @brief Outputs collected while stripping URCs from a modem byte stream.
 */
struct DemuxOutput {
    std::vector<Message> status_reports; ///< Decoded @c +CDS SMS-STATUS-REPORT PDUs
    std::vector<Message> mt_messages; ///< Decoded @c +CMT SMS-DELIVER (or similar) PDUs
    std::vector<InboundIndication> indications; ///< Parsed @c +CMTI / @c +CDSI lines
};

/**
 * @brief Strips recognized URC blocks from @p stream into @p out.
 * @details Incomplete trailing URC fragments remain in @p stream.
 * @param stream Mutable modem text; complete URC blocks are erased.
 * @param out Receives decoded PDUs and parsed storage indications.
 */
void demux(std::string& stream, DemuxOutput& out);

} // namespace comettextel::detail::modem::urc
