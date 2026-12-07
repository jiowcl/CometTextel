/**
 * @file receive_example.cpp
 * @brief Reads the modem inbox and prints full message bodies.
 *
 * Optionally waits for demuxed inbound URCs (@c +CMTI / @c +CDSI / @c +CMT)
 * before listing stored messages with @c AT+CMGL. Direct @c +CMT deliveries are
 * printed from the MT poll queue; storage indications trigger an inbox list.
 *
 * Usage:
 *   comettextel_receive_example <port> [wait_seconds]
 *   comettextel_receive_example COM3
 *   comettextel_receive_example COM3 15
 *
 * @author Ji-Feng Tsai (Jiowcl)
 * @email jiowcl@gmail.com
 * @copyright Copyright (c) 2026 Jiowcl. All rights reserved.
 */

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

#include "example_common.hpp"

int main(int argc, char* argv[])
{
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <port> [wait_seconds]\n";
        return 1;
    }

    const int wait_seconds = (argc >= 3) ? std::atoi(argv[2]) : 0;
    if (wait_seconds < 0) {
        std::cerr << "wait_seconds must be >= 0\n";
        return 1;
    }

    comettextel::GsmModem modem;
    if (const auto ec = modem.open_and_init(argv[1], example::default_config()); ec) {
        std::cerr << "open/init failed: " << ec.message() << '\n';
        return 2;
    }

    bool list_stored_inbox = true;
    if (wait_seconds > 0) {
        std::cout << "Waiting up to " << wait_seconds
                  << "s for inbound URC notifications...\n";
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(wait_seconds);

        comettextel::ResponseBuffer drain;
        bool saw_event = false;
        while (std::chrono::steady_clock::now() < deadline) {
            const auto status = modem.poll_response(drain);
            if (status == comettextel::ModemResponse::Error) {
                std::cerr << "modem error while waiting:\n" << drain.data << '\n';
                return 3;
            }
            drain.data.clear();

            if (modem.pending_inbound_indications() > 0 ||
                modem.pending_mt_messages() > 0) {
                saw_event = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (!saw_event) {
            std::cout << "No inbound URC within the wait window; listing stored inbox\n";
        }
    }

    while (modem.pending_mt_messages() > 0) {
        comettextel::Message mt;
        if (const auto ec = modem.poll_mt_message(mt); ec) {
            break;
        }
        std::cout << "Direct +CMT delivery:\n";
        example::print_message_summary(mt, true);
        // Direct TE delivery may still leave copies in storage; keep listing.
        list_stored_inbox = true;
    }

    while (modem.pending_inbound_indications() > 0) {
        comettextel::InboundIndication indication;
        if (const auto ec = modem.poll_inbound_indication(indication); ec) {
            break;
        }
        const char* kind =
            indication.kind == comettextel::InboundIndicationKind::StatusReportStored
                ? "+CDSI"
                : "+CMTI";
        std::cout << "Detected " << kind << " " << indication.memory << ","
                  << indication.index << '\n';
        list_stored_inbox = true;
    }

    if (!list_stored_inbox) {
        return 0;
    }

    if (const auto ec = modem.request_message_list(); ec) {
        std::cerr << "AT+CMGL failed: " << ec.message() << '\n';
        return 4;
    }

    comettextel::ResponseBuffer buffer;
    if (const auto ec = modem.wait_until_ok(buffer, std::chrono::seconds(10)); ec) {
        std::cerr << "wait for inbox failed: " << ec.message() << '\n';
        std::cerr << buffer.data << '\n';
        return 5;
    }

    const auto messages = comettextel::GsmModem::parse_message_list(buffer);
    std::cout << "Inbox contains " << messages.size() << " message(s)\n";
    for (const auto& message : messages) {
        example::print_message_summary(message, true);
    }

    return 0;
}
