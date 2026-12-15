#include "Ui/DeviceRail.h"

#include "Core/ByteSize.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Monitor.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/PulseSquare.h"
#include "Ui/Widgets.h"

namespace Ui
{
    namespace
    {
        constexpr i32 HEADER_HEIGHT = 22;
        constexpr i32 ROW_HEIGHT = 30;
        constexpr i32 ROW_GAP = 4;
        constexpr i32 FIRST_ROW_Y = Layout::CONTENT_TOP + HEADER_HEIGHT + ROW_GAP;
        constexpr i32 ROW_PADDING = 11;
        constexpr i32 LABEL_OFFSET = 17;
        constexpr i32 DETAIL_GAP = 9;

        // The spinner and the pulsing square are 9 pixels wide, and 1 pixel wider than the glyph of a state.
        constexpr i32 BUSY_LABEL_OFFSET = 18;

        enum class RowKind : u8
        {
            // A dash.
            EMPTY,

            // A turning outline: the monitor probes the device, or the worker reads it.
            BUSY,

            // A pulsing outline: the device spins up or mounts.
            SPINNING_UP,

            // A filled square.
            READY,
        };

        struct Row
        {
            std::string_view Label;
            std::string_view Detail;
            RowKind Kind;
        };

        // The rail lists each MMCE under the memory card slot that holds it.
        constexpr Storage::DeviceId RAIL_ORDER[Storage::DEVICE_COUNT] = {
            Storage::DeviceId::MEMORY_CARD_1, Storage::DeviceId::MMCE_1, Storage::DeviceId::MEMORY_CARD_2,
            Storage::DeviceId::MMCE_2,        Storage::DeviceId::USB,    Storage::DeviceId::DISC,
            Storage::DeviceId::HOST,
        };

        bool IsScanned(const Storage::DeviceId id)
        {
            const Storage::AppScanProgress scan = Storage::ProgressOfAppScan();
            return scan.IsScanning && scan.Device == id;
        }

        RowKind KindOf(const Storage::DeviceId id)
        {
            const Storage::DeviceState state = Storage::StateOf(id);

            if (state == Storage::DeviceState::PROBING) return RowKind::BUSY;
            if (state == Storage::DeviceState::MOUNTING) return RowKind::SPINNING_UP;
            if (!Storage::IsReadable(state)) return RowKind::EMPTY;

            return IsScanned(id) ? RowKind::BUSY : RowKind::READY;
        }

        std::string_view WordOf(const Storage::DeviceState state)
        {
            switch (state)
            {
            case Storage::DeviceState::PROBING: return "reading";
            case Storage::DeviceState::MOUNTING: return "spinning up";
            case Storage::DeviceState::SLOW: return "slow";
            case Storage::DeviceState::UNRESPONSIVE: return "no answer";
            case Storage::DeviceState::REMOVED: return "removed";
            default: return "empty";
            }
        }

        Core::FixedString<16> DetailOf(const Storage::DeviceId id, const RowKind kind)
        {
            const Storage::DeviceState state = Storage::StateOf(id);

            if (kind == RowKind::BUSY && !Storage::IsReadable(state)) return Core::FixedString<16>(WordOf(state));
            if (kind == RowKind::BUSY) return Core::FixedString<16>("reading");
            if (kind != RowKind::READY) return Core::FixedString<16>(WordOf(state));
            if (state == Storage::DeviceState::SLOW) return Core::FixedString<16>(WordOf(state));

            u32 bytes = 0;
            return Storage::FreeBytesOf(id, bytes) ? Core::FormatByteSize(bytes) : Core::FixedString<16>();
        }

        RowLook LookOf(const bool isCurrent, const bool hasFocus, const RowKind kind)
        {
            if (isCurrent) return hasFocus ? RowLook::FOCUSED : RowLook::SELECTED;

            return kind == RowKind::EMPTY ? RowLook::PLAIN : RowLook::GLASS;
        }

        // The strong face is wider. A label that does not fit in it uses the regular face.
        const Gs::LoadedFont& LabelFontFor(const Gs::LoadedFont& wanted, const Gs::LoadedFont& regular,
                                           const std::string_view label, const i32 room)
        {
            return Gs::MeasureText(*wanted.Data, label) <= room ? wanted : regular;
        }

        void DrawRow(Gs::DrawList& list, const i32 y, const Row& row, const bool isCurrent, const bool hasFocus,
                     const Fonts& fonts)
        {
            const Gs::Rect rect = {Layout::SAFE_LEFT, y, Layout::RAIL_WIDTH, ROW_HEIGHT};
            const i32 centreY = y + ROW_HEIGHT / 2;
            const i32 glyphX = rect.X + ROW_PADDING;
            const bool isEmpty = row.Kind == RowKind::EMPTY;
            const bool isAnimated = row.Kind == RowKind::BUSY || row.Kind == RowKind::SPINNING_UP;
            const i32 labelOffset = isAnimated ? BUSY_LABEL_OFFSET : LABEL_OFFSET;
            const Gs::LoadedFont& labelFont = isCurrent ? fonts.BodyStrong : fonts.Body;
            const Gs::Color labelColor = isEmpty ? Palette::DIM : Palette::TEXT;
            const Gs::Color detailColor = isCurrent && !isEmpty ? Palette::TEXT : Palette::DIM;

            if (!isCurrent) DrawRowPane(list, rect, LookOf(false, hasFocus, row.Kind));

            if (row.Kind == RowKind::BUSY)
            {
                DrawSpinner(list, glyphX, centreY, Palette::TEXT, SPINNER_SMALL_SIZE);
            }
            else if (row.Kind == RowKind::SPINNING_UP)
            {
                DrawPulseSquare(list, glyphX, centreY, Palette::TEXT);
            }
            else
            {
                DrawStateGlyph(list, glyphX, centreY, !isEmpty);
            }

            const i32 labelX = glyphX + labelOffset;
            const i32 detailRight = rect.X + rect.Width - ROW_PADDING;
            const i32 detailWidth = DrawTextRight(list, fonts.Small, detailRight, centreY, row.Detail, detailColor);
            const i32 labelRoom = detailRight - detailWidth - DETAIL_GAP - labelX;

            DrawTextFitted(list, LabelFontFor(labelFont, fonts.Body, row.Label, labelRoom), labelX, centreY, labelRoom,
                           row.Label, labelColor);
        }

        void DrawHeader(Gs::DrawList& list, const Fonts& fonts)
        {
            const i32 centreY = Layout::CONTENT_TOP + HEADER_HEIGHT / 2;

            DrawTextMiddle(list, fonts.Small, Layout::SAFE_LEFT, centreY, "Devices", Palette::DIM);
        }
    }

    i32 DeviceRailRowCount()
    {
        i32 count = 0;
        for (const Storage::DeviceId id : RAIL_ORDER)
        {
            if (Storage::IsListed(id)) count++;
        }

        return count;
    }

    bool DeviceOfRailRow(const i32 row, Storage::DeviceId& device)
    {
        i32 listedRow = 0;
        for (const Storage::DeviceId id : RAIL_ORDER)
        {
            if (!Storage::IsListed(id)) continue;

            if (listedRow++ != row) continue;

            device = id;
            return true;
        }

        return false;
    }

    i32 RailRowOfDevice(const Storage::DeviceId device)
    {
        i32 listedRow = 0;
        for (const Storage::DeviceId id : RAIL_ORDER)
        {
            if (!Storage::IsListed(id)) continue;
            if (id == device) return listedRow;

            listedRow++;
        }

        return -1;
    }

    Gs::Rect RailRowRect(const i32 row)
    {
        return {Layout::SAFE_LEFT, FIRST_ROW_Y + row * (ROW_HEIGHT + ROW_GAP), Layout::RAIL_WIDTH, ROW_HEIGHT};
    }

    void DrawDeviceRail(Gs::DrawList& list, const i32 current, const bool hasFocus, const FocusGlide& pane,
                        const Fonts& fonts)
    {
        DrawHeader(list, fonts);
        DrawRowPane(list, PaneOf(pane), hasFocus ? RowLook::FOCUSED : RowLook::SELECTED);

        i32 row = 0;
        for (const Storage::DeviceId id : RAIL_ORDER)
        {
            if (!Storage::IsListed(id)) continue;

            const RowKind kind = KindOf(id);
            const Core::FixedString<16> detail = DetailOf(id, kind);
            const i32 y = RailRowRect(row).Y;

            DrawRow(list, y, {Storage::Describe(id).Label, detail.View(), kind}, current == row, hasFocus, fonts);
            row++;
        }
    }
}
