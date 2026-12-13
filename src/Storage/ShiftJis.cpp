#include "Storage/ShiftJis.h"

namespace Storage
{
    namespace
    {
        constexpr u8 FIRST_PRINTABLE = 0x20;
        constexpr u8 LAST_ASCII = 0x7E;
        constexpr u8 FIRST_HALF_WIDTH_KANA = 0xA1;
        constexpr u8 LAST_HALF_WIDTH_KANA = 0xDF;
        constexpr u32 HALF_WIDTH_KANA_BASE = 0xFF61;

        constexpr u32 ROW_PUNCTUATION = 1;
        constexpr u32 ROW_FULL_WIDTH_ASCII = 3;
        constexpr u32 ROW_HIRAGANA = 4;
        constexpr u32 ROW_KATAKANA = 5;

        constexpr u32 FULL_WIDTH_DIGIT_BASE = 0xFF10;
        constexpr u32 FULL_WIDTH_UPPER_BASE = 0xFF21;
        constexpr u32 FULL_WIDTH_LOWER_BASE = 0xFF41;
        constexpr u32 HIRAGANA_BASE = 0x3041;
        constexpr u32 KATAKANA_BASE = 0x30A1;
        constexpr u32 HIRAGANA_CELLS = 83;
        constexpr u32 KATAKANA_CELLS = 86;

        // JIS X 0208 row 1, cells 1 to 94.
        constexpr u16 PUNCTUATION[94] = {
            0x3000, 0x3001, 0x3002, 0xFF0C, 0xFF0E, 0x30FB, 0xFF1A, 0xFF1B,
            0xFF1F, 0xFF01, 0x309B, 0x309C, 0x00B4, 0xFF40, 0x00A8, 0xFF3E,
            0xFFE3, 0xFF3F, 0x30FD, 0x30FE, 0x309D, 0x309E, 0x3003, 0x4EDD,
            0x3005, 0x3006, 0x3007, 0x30FC, 0x2015, 0x2010, 0xFF0F, 0xFF3C,
            0x301C, 0x2016, 0xFF5C, 0x2026, 0x2025, 0x2018, 0x2019, 0x201C,
            0x201D, 0xFF08, 0xFF09, 0x3014, 0x3015, 0xFF3B, 0xFF3D, 0xFF5B,
            0xFF5D, 0x3008, 0x3009, 0x300A, 0x300B, 0x300C, 0x300D, 0x300E,
            0x300F, 0x3010, 0x3011, 0xFF0B, 0x2212, 0x00B1, 0x00D7, 0x00F7,
            0xFF1D, 0x2260, 0xFF1C, 0xFF1E, 0x2266, 0x2267, 0x221E, 0x2234,
            0x2642, 0x2640, 0x00B0, 0x2032, 0x2033, 0x2103, 0xFFE5, 0xFF04,
            0xFFE0, 0xFFE1, 0xFF05, 0xFF03, 0xFF06, 0xFF0A, 0xFF20, 0x00A7,
            0x2606, 0x2605, 0x25CB, 0x25CF, 0x25CE, 0x25C7,
        };
        struct JisCell
        {
            u32 Row;
            u32 Cell;
        };

        bool IsLeadByte(const u8 byte)
        {
            return (byte >= 0x81 && byte <= 0x9F) || (byte >= 0xE0 && byte <= 0xFC);
        }

        bool IsTrailByte(const u8 byte)
        {
            return byte >= 0x40 && byte <= 0xFC && byte != 0x7F;
        }

        // Row and cell are 1 to 94.
        JisCell CellOf(const u8 lead, const u8 trail)
        {
            const u32 pair = lead <= 0x9F ? lead - 0x81u : lead - 0xC1u;
            JisCell cell = {pair * 2 + 1, 0};

            if (trail >= 0x9F)
            {
                cell.Row++;
                cell.Cell = trail - 0x9Eu;
            }
            else
            {
                cell.Cell = trail - (trail >= 0x80 ? 0x40u : 0x3Fu);
            }

            return cell;
        }

        bool IsInRange(const u32 value, const u32 first, const u32 last)
        {
            return value >= first && value <= last;
        }

        u32 CodePointOfCell(const JisCell cell)
        {
            if (cell.Row == ROW_PUNCTUATION) return PUNCTUATION[cell.Cell - 1];

            if (cell.Row == ROW_FULL_WIDTH_ASCII)
            {
                if (IsInRange(cell.Cell, 16, 25)) return FULL_WIDTH_DIGIT_BASE + (cell.Cell - 16);
                if (IsInRange(cell.Cell, 33, 58)) return FULL_WIDTH_UPPER_BASE + (cell.Cell - 33);
                if (IsInRange(cell.Cell, 65, 90)) return FULL_WIDTH_LOWER_BASE + (cell.Cell - 65);
            }

            if (cell.Row == ROW_HIRAGANA && cell.Cell <= HIRAGANA_CELLS) return HIRAGANA_BASE + (cell.Cell - 1);
            if (cell.Row == ROW_KATAKANA && cell.Cell <= KATAKANA_CELLS) return KATAKANA_BASE + (cell.Cell - 1);

            return REPLACEMENT_CHARACTER;
        }
    }

    u32 DecodeShiftJis(const std::span<const u8> bytes, usize& used)
    {
        used = 1;
        const u8 first = bytes[0];

        if (first >= FIRST_PRINTABLE && first <= LAST_ASCII) return first;
        if (first >= FIRST_HALF_WIDTH_KANA && first <= LAST_HALF_WIDTH_KANA)
        {
            return HALF_WIDTH_KANA_BASE + (first - FIRST_HALF_WIDTH_KANA);
        }

        if (!IsLeadByte(first) || bytes.size() < 2 || !IsTrailByte(bytes[1])) return REPLACEMENT_CHARACTER;

        used = 2;
        return CodePointOfCell(CellOf(first, bytes[1]));
    }

    usize EncodeUtf8(const u32 codePoint, char* const out)
    {
        if (codePoint < 0x80)
        {
            out[0] = static_cast<char>(codePoint);
            return 1;
        }

        if (codePoint < 0x800)
        {
            out[0] = static_cast<char>(0xC0 | (codePoint >> 6));
            out[1] = static_cast<char>(0x80 | (codePoint & 0x3F));
            return 2;
        }

        if (codePoint < 0x10000)
        {
            out[0] = static_cast<char>(0xE0 | (codePoint >> 12));
            out[1] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out[2] = static_cast<char>(0x80 | (codePoint & 0x3F));
            return 3;
        }

        out[0] = static_cast<char>(0xF0 | (codePoint >> 18));
        out[1] = static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        out[2] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out[3] = static_cast<char>(0x80 | (codePoint & 0x3F));
        return 4;
    }
}
