// CometTextel.NET - CometTextel API for .NET
// Copyright (c) 2026 Jiowcl. All rights reserved.

using System.Runtime.InteropServices;
using System.Text;

namespace CometTextel.NET.Core.Native
{
    /// <summary>
    /// Native methods for the CometTextel C ABI.
    /// </summary>
    internal static class NativeMethods
    {
        // DLL name for the CometTextel library.
        internal const string DllName = "comettextel";

        // Legacy API version.
        internal const int LegacyApiVersion = 1;

        // Status report API version.
        internal const int StatusReportApiVersion = 2;

        // Modem Status Report poll API version.
        internal const int ModemStatusReportApiVersion = 3;

        // Modem vendor profiles API version.
        internal const int ModemProfileApiVersion = 4;

        // C ABI feature version that exports inbound / MT poll APIs.
        internal const int InboundIndicationApiVersion = 5;

        /// <summary>
        /// Returns the native C ABI feature version.
        /// </summary>
        /// <returns>The native C ABI feature version.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl,
            EntryPoint = "ct_api_version")]
        private static extern int ct_api_version_native();

        /// <summary>
        /// Tries to get the native C ABI feature version.
        /// </summary>
        /// <param name="version">The native C ABI feature version.</param>
        /// <returns>True if the native C ABI feature version was successfully retrieved; otherwise, false.</returns>
        internal static bool TryGetApiVersion(
            out int version)
        {
            try
            {
                version = ct_api_version_native();

                return true;
            }
            catch (EntryPointNotFoundException)
            {
                version = LegacyApiVersion;
                return false;
            }
        }

        /// <summary>
        /// Gets the status string for a given status code.
        /// </summary>
        /// <param name="status">The status code.</param>
        /// <returns>The status string.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern IntPtr ct_status_string(int status);

        /// <summary>
        /// Creates a modem.
        /// </summary>
        /// <returns>The modem.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern IntPtr ct_modem_create();

        /// <summary>
        /// Destroys a modem.
        /// </summary>
        /// <param name="modem">The modem to destroy.</param>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern void ct_modem_destroy(IntPtr modem);

        /// <summary>
        /// Sets the modem profile.
        /// </summary>
        /// <param name="modem">The modem to set the profile for.</param>
        /// <param name="profile">The profile to set.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_set_profile(IntPtr modem, int profile);

        /// <summary>
        /// Gets the modem profile.
        /// </summary>
        /// <param name="modem">The modem to get the profile for.</param>
        /// <param name="outProfile">The output profile.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_get_profile(IntPtr modem, out int outProfile);

        /// <summary>
        /// Gets the resolved modem profile.
        /// </summary>
        /// <param name="modem">The modem to get the resolved profile for.</param>
        /// <param name="outProfile">The output resolved profile.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_get_resolved_profile(IntPtr modem, out int outProfile);

        /// <summary>
        /// Gets the modem identity.
        /// </summary>
        /// <param name="modem">The modem to get the identity for.</param>
        /// <param name="manufacturer">The output manufacturer.</param>
        /// <param name="manufacturerCap">The capacity of the manufacturer buffer.</param>
        /// <param name="model">The output model.</param>
        /// <param name="modelCap">The capacity of the model buffer.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_get_identity(
            IntPtr modem,
            byte[] manufacturer,
            int manufacturerCap,
            byte[] model,
            int modelCap);

        /// <summary>
        /// Opens a modem.
        /// </summary>
        /// <param name="modem">The modem to open.</param>
        /// <param name="port">The port to open.</param>
        /// <param name="baudRate">The baud rate to use.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_open(
            IntPtr modem,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string port,
            uint baudRate);

        /// <summary>
        /// Sends a message to the modem.
        /// </summary>
        /// <param name="modem">The modem to send the message to.</param>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to send.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_send(
            IntPtr modem,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            int timeoutMs);

        /// <summary>
        /// Sends an SMS with explicit relative TP-VP and TP-SRR options.
        /// </summary>
        /// <param name="modem">The modem to send the message to.</param>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to send.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="relativeValidityPeriod">The relative validity period.</param>
        /// <param name="requestStatusReport">The request status report.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_send_ex(
            IntPtr modem,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            int relativeValidityPeriod,
            int requestStatusReport,
            int timeoutMs);

        /// <summary>
        /// Lists messages from the modem.
        /// </summary>
        /// <param name="modem">The modem to list messages from.</param>
        /// <param name="outMessages">The output messages.</param>
        /// <param name="maxCount">The maximum number of messages to list.</param>
        /// <param name="outCount">The number of messages listed.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_list(
            IntPtr modem,
            [Out] CtMessage[] outMessages,
            int maxCount,
            out int outCount,
            int timeoutMs);

        /// <summary>
        /// Deletes a message from the modem.
        /// </summary>
        /// <param name="modem">The modem to delete the message from.</param>
        /// <param name="index">The index of the message to delete.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_delete(IntPtr modem, int index, int timeoutMs);

        /// <summary>
        /// Drains unsolicited modem input and returns one SMS-STATUS-REPORT.
        /// </summary>
        /// <param name="modem">The modem to poll the status report from.</param>
        /// <param name="outReport">The output status report.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_poll_status_report(
            IntPtr modem,
            out CtStatusReport outReport,
            int timeoutMs);

        /// <summary>
        /// Drains unsolicited modem input and returns one <c>+CMTI</c> / <c>+CDSI</c>.
        /// </summary>
        /// <param name="modem">The modem to poll.</param>
        /// <param name="outIndication">The output indication.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_poll_inbound_indication(
            IntPtr modem,
            out CtInboundIndication outIndication,
            int timeoutMs);

        /// <summary>
        /// Drains unsolicited modem input and returns one <c>+CMT</c> message.
        /// </summary>
        /// <param name="modem">The modem to poll.</param>
        /// <param name="outMessage">The output message.</param>
        /// <param name="timeoutMs">The timeout in milliseconds.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_poll_mt_message(
            IntPtr modem,
            out CtMessage outMessage,
            int timeoutMs);

        /// <summary>
        /// Sends one AT command and waits for a final OK or ERROR.
        /// </summary>
        /// <param name="modem">The modem handle.</param>
        /// <param name="command">Command bytes; a trailing CR is appended when missing.</param>
        /// <param name="outResponse">Buffer receiving accumulated modem text.</param>
        /// <param name="outResponseCap">Capacity of <paramref name="outResponse"/> in bytes.</param>
        /// <param name="timeoutMs">Maximum wait for OK/ERROR.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_modem_run_at_command(
            IntPtr modem,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string command,
            byte[] outResponse,
            int outResponseCap,
            int timeoutMs);

        /// <summary>
        /// Encodes a PDU hex string into a <c>ct_message</c>.
        /// </summary>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to encode.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="outHex">The encoded PDU hex string.</param>
        /// <param name="outHexCap">The capacity of the output buffer.</param>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_encode_submit(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            byte[] outHex,
            UIntPtr outHexCap);

        /// <summary>
        /// Encodes a submit PDU with explicit relative TP-VP and TP-SRR options.
        /// Pass -1 for <paramref name="relativeValidityPeriod"/> to omit TP-VP.
        /// </summary>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to encode.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="relativeValidityPeriod">The relative validity period.</param>
        /// <param name="requestStatusReport">The request status report.</param>
        /// <param name="outHex">The encoded PDU hex string.</param>
        /// <param name="outHexCap">The capacity of the output buffer.</param>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_encode_submit_ex(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            int relativeValidityPeriod,
            int requestStatusReport,
            byte[] outHex,
            UIntPtr outHexCap);

        /// <summary>
        /// Encodes one or more submit PDUs (newline-separated hex). Auto-splits with concat UDH.
        /// </summary>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to encode.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="outHex">The encoded PDU hex string.</param>
        /// <param name="outHexCap">The capacity of the output buffer.</param>
        /// <param name="outCount">The number of PDU hex strings encoded.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_encode_submit_segments(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            byte[] outHex,
            UIntPtr outHexCap,
            out int outCount);

        /// <summary>
        /// Encodes submit PDUs with explicit relative TP-VP and TP-SRR options.
        /// </summary>
        /// <param name="smsc">The SMSC address.</param>
        /// <param name="destination">The destination address.</param>
        /// <param name="text">The text to encode.</param>
        /// <param name="dcs">The data coding scheme.</param>
        /// <param name="relativeValidityPeriod">The relative validity period.</param>
        /// <param name="requestStatusReport">The request status report.</param>
        /// <param name="outHex">The encoded PDU hex string.</param>
        /// <param name="outHexCap">The capacity of the output buffer.</param>
        /// <param name="outCount">The number of PDU hex strings encoded.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_encode_submit_segments_ex(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? smsc,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            int dcs,
            int relativeValidityPeriod,
            int requestStatusReport,
            byte[] outHex,
            UIntPtr outHexCap,
            out int outCount);

        /// <summary>
        /// Decodes a PDU hex string into a <c>ct_message</c>.
        /// </summary>
        /// <param name="pduHex">The PDU hex string to decode.</param>
        /// <param name="outMessage">The decoded message.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_decode(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string pduHex,
            out CtMessage outMessage);

        /// <summary>
        /// Decodes an SMS-STATUS-REPORT PDU.
        /// </summary>
        /// <param name="pduHex">The PDU hex string to decode.</param>
        /// <param name="outReport">The decoded status report.</param>
        /// <returns>The error code.</returns>
        [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
        public static extern int ct_pdu_decode_status_report(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string pduHex,
            out CtStatusReport outReport);

        /// <summary>
        /// Decodes a NUL-terminated UTF-8 byte field from native memory.
        /// </summary>
        /// <param name="bytes">The bytes to decode.</param>
        /// <returns>The decoded string.</returns>
        public static string Utf8Z(
            byte[]? bytes)
        {
            if (bytes == null || bytes.Length == 0)
            {
                return string.Empty;
            }

            int end = Array.IndexOf(bytes, (byte)0);

            if (end < 0)
            {
                end = bytes.Length;
            }

            return end == 0 ? string.Empty : Encoding.UTF8.GetString(bytes, 0, end);
        }
    }
}
