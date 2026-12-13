#include "Launch/LaunchArgs.h"
#include "Storage/IcnModel.h"
#include "Storage/IconSys.h"
#include "Storage/ShiftJis.h"
#include "Storage/WalkRules.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const text, const int line)
    {
        checks++;
        if (condition) return;

        failures++;
        std::printf("FAIL line %d: %s\n", line, text);
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using Bytes = std::vector<u8>;

    void PutU16(Bytes& bytes, const usize at, const u32 value)
    {
        bytes[at] = static_cast<u8>(value);
        bytes[at + 1] = static_cast<u8>(value >> 8);
    }

    void PutU32(Bytes& bytes, const usize at, const u32 value)
    {
        PutU16(bytes, at, value & 0xFFFF);
        PutU16(bytes, at + 2, value >> 16);
    }

    void PutFloat(Bytes& bytes, const usize at, const float value)
    {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        PutU32(bytes, at, bits);
    }

    void AppendU16(Bytes& bytes, const u32 value)
    {
        bytes.push_back(static_cast<u8>(value));
        bytes.push_back(static_cast<u8>(value >> 8));
    }

    void AppendU32(Bytes& bytes, const u32 value)
    {
        AppendU16(bytes, value & 0xFFFF);
        AppendU16(bytes, value >> 16);
    }

    void AppendFloat(Bytes& bytes, const float value)
    {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        AppendU32(bytes, bits);
    }

    u32 Decode(const Bytes& bytes, usize& used)
    {
        return Storage::DecodeShiftJis(std::span<const u8>(bytes), used);
    }

    void TestShiftJis()
    {
        usize used = 0;

        CHECK(Decode({'A'}, used) == 'A' && used == 1);
        CHECK(Decode({0xB1}, used) == 0xFF71 && used == 1);
        CHECK(Decode({0x82, 0x60}, used) == 0xFF21 && used == 2);
        CHECK(Decode({0x82, 0x4F}, used) == 0xFF10 && used == 2);
        CHECK(Decode({0x82, 0x81}, used) == 0xFF41 && used == 2);
        CHECK(Decode({0x82, 0xA0}, used) == 0x3042 && used == 2);
        CHECK(Decode({0x82, 0xF1}, used) == 0x3093 && used == 2);
        CHECK(Decode({0x83, 0x41}, used) == 0x30A2 && used == 2);
        CHECK(Decode({0x83, 0x96}, used) == 0x30F6 && used == 2);
        CHECK(Decode({0x81, 0x40}, used) == 0x3000 && used == 2);
        CHECK(Decode({0x81, 0x41}, used) == 0x3001 && used == 2);
        CHECK(Decode({0x81, 0x5B}, used) == 0x30FC && used == 2);
        CHECK(Decode({0x81, 0x7E}, used) == 0x00D7 && used == 2);
        CHECK(Decode({0x81, 0x80}, used) == 0x00F7 && used == 2);
        CHECK(Decode({0x81, 0x90}, used) == 0xFF04 && used == 2);
        CHECK(Decode({0x81, 0x9E}, used) == 0x25C7 && used == 2);
        CHECK(Decode({0x88, 0xEA}, used) == Storage::REPLACEMENT_CHARACTER && used == 2);
        CHECK(Decode({0x81}, used) == Storage::REPLACEMENT_CHARACTER && used == 1);
        CHECK(Decode({0x81, 0x20}, used) == Storage::REPLACEMENT_CHARACTER && used == 1);
        CHECK(Decode({0x81, 0x7F}, used) == Storage::REPLACEMENT_CHARACTER && used == 1);
        CHECK(Decode({0x01}, used) == Storage::REPLACEMENT_CHARACTER && used == 1);
        CHECK(Decode({0xFF}, used) == Storage::REPLACEMENT_CHARACTER && used == 1);

        char out[4];
        CHECK(Storage::EncodeUtf8('A', out) == 1 && out[0] == 'A');
        CHECK(Storage::EncodeUtf8(0x00D7, out) == 2 && static_cast<u8>(out[0]) == 0xC3 && static_cast<u8>(out[1]) == 0x97);
        CHECK(Storage::EncodeUtf8(0x3042, out) == 3 && static_cast<u8>(out[0]) == 0xE3 && static_cast<u8>(out[1]) == 0x81 &&
              static_cast<u8>(out[2]) == 0x82);
    }

    Bytes MakeIconSys()
    {
        Bytes bytes(Storage::ICON_SYS_SIZE, 0);
        std::memcpy(bytes.data(), "PS2D", 4);
        PutU16(bytes, 6, 4);

        const u8 title[] = {'M', 'y', ' ', 0x82, 0xA0, 'X', 'Y'};
        std::memcpy(bytes.data() + 192, title, sizeof(title));

        for (u32 corner = 0; corner < 4; corner++)
        {
            for (u32 channel = 0; channel < 4; channel++) PutU32(bytes, 16 + corner * 16 + channel * 4, corner * 16 + channel);
        }

        PutFloat(bytes, 80, 0.5f);
        PutFloat(bytes, 84, -0.5f);
        PutFloat(bytes, 88, 0.25f);
        PutFloat(bytes, 128, 1.0f);
        PutFloat(bytes, 176, 0.125f);

        std::memcpy(bytes.data() + 260, "list.icn", 8);
        std::memcpy(bytes.data() + 324, "copy.icn", 8);
        std::memcpy(bytes.data() + 388, "del.icn", 7);
        return bytes;
    }

    Storage::IconSysResult ParseSys(const Bytes& bytes, Storage::IconSys& icon)
    {
        return Storage::ParseIconSys(std::span<const u8>(bytes), icon);
    }

    std::string TitleWithBreak(const char* title, const u32 lineBreak)
    {
        Bytes bytes = MakeIconSys();
        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, title, std::strlen(title));
        PutU16(bytes, 6, lineBreak);

        Storage::IconSys icon;
        if (ParseSys(bytes, icon) != Storage::IconSysResult::OK) return "";

        return std::string(Storage::TitleAsAscii(icon).View());
    }

    void TestTitleBreak()
    {
        CHECK(TitleWithBreak("BOOT SettingsSystem Folder", 13) == "BOOT Settings System Folder");
        CHECK(TitleWithBreak("Applications System Folder", 17) == "Applications System Folder");
        CHECK(TitleWithBreak("Saved \x82\x60\x82\x81game", 10) == "Saved Aagame");
        CHECK(TitleWithBreak("Part 1Part 2", 6) == "Part 1 Part 2");
        CHECK(TitleWithBreak("Name Two", 5) == "Name Two");
    }

    void TestIconSys()
    {
        Storage::IconSys icon;
        Bytes bytes = MakeIconSys();

        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(icon.Title.View() == "My \xE3\x81\x82XY");
        CHECK(icon.HasLineBreak && icon.LineBreak == 6);
        CHECK(Storage::TitleAsOneLine(icon).View() == "My \xE3\x81\x82 XY");
        CHECK(icon.Background[0][0] == 0 && icon.Background[3][3] == 51);
        CHECK(icon.LightDirection[0][0] == 0.5f && icon.LightDirection[0][1] == -0.5f);
        CHECK(icon.LightColour[0][0] == 1.0f && icon.Ambient[0] == 0.125f);
        CHECK(icon.ListIcon.View() == "list.icn" && icon.CopyIcon.View() == "copy.icn" && icon.DeleteIcon.View() == "del.icn");

        bytes[0] = 'X';
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::BAD_MAGIC);

        const Bytes whole = MakeIconSys();
        for (usize size = 0; size < 452; size++)
        {
            const Bytes cut(whole.begin(), whole.begin() + static_cast<long>(size));
            CHECK(ParseSys(cut, icon) == Storage::IconSysResult::TOO_SHORT);
        }

        const Bytes empty;
        CHECK(ParseSys(empty, icon) == Storage::IconSysResult::TOO_SHORT);
    }

    void TestIconSysHostile()
    {
        Storage::IconSys icon;

        Bytes bytes = MakeIconSys();
        PutU16(bytes, 6, 0xFFFF);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK && !icon.HasLineBreak);

        bytes = MakeIconSys();
        std::memset(bytes.data() + 192, 'A', 68);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK && icon.Title.Size() == 68);

        bytes = MakeIconSys();
        std::memset(bytes.data() + 192, 0x82, 68);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK && !icon.Title.IsCut());

        bytes = MakeIconSys();
        std::memset(bytes.data() + 192, 0, 68);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK && icon.Title.IsEmpty() && !icon.HasLineBreak);

        bytes = MakeIconSys();
        PutU32(bytes, 16, 0xFFFFFFFFu);
        PutU32(bytes, 20, 0x7FFFFFFFu);
        PutFloat(bytes, 80, std::nanf(""));
        PutFloat(bytes, 84, INFINITY);
        PutFloat(bytes, 128, 99.0f);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(icon.Background[0][0] == 0 && icon.Background[0][1] == 255);
        CHECK(icon.LightDirection[0][0] == 0.0f && icon.LightDirection[0][1] == 0.0f && icon.LightColour[0][0] == 1.0f);

        bytes = MakeIconSys();
        std::memcpy(bytes.data() + 260, "../x.icn", 8);
        std::memset(bytes.data() + 324, 'a', 64);
        std::memcpy(bytes.data() + 388, "..", 3);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(icon.ListIcon.IsEmpty() && icon.CopyIcon.Size() == 64 && icon.DeleteIcon.IsEmpty());
    }

    // `vertices` vertices, `shapes` shapes, one frame with two keys.
    Bytes MakeIcn(const u32 shapes, const u32 textureType, const Bytes& texture, const u32 vertices = 3)
    {
        Bytes bytes;
        AppendU32(bytes, 0x00010000);
        AppendU32(bytes, shapes);
        AppendU32(bytes, textureType);
        AppendU32(bytes, 0x3F800000);
        AppendU32(bytes, vertices);

        for (u32 v = 0; v < vertices; v++)
        {
            for (u32 s = 0; s < shapes; s++)
            {
                AppendU16(bytes, v * 10 + s);
                AppendU16(bytes, 0xFFFF);
                AppendU16(bytes, 3);
                AppendU16(bytes, 0);
            }

            for (u32 i = 0; i < 4; i++) AppendU16(bytes, 100 + v + i);

            AppendU16(bytes, 0x1000 + v);
            AppendU16(bytes, 0x0800);
            bytes.insert(bytes.end(), {static_cast<u8>(v), 2, 3, 0x80});
        }

        AppendU32(bytes, 1);
        AppendU32(bytes, 30);
        AppendFloat(bytes, 1.0f);
        AppendU32(bytes, 0);
        AppendU32(bytes, 1);
        AppendU32(bytes, 0);
        AppendU32(bytes, 2);
        AppendFloat(bytes, 1.0f);
        AppendFloat(bytes, 0.5f);
        AppendFloat(bytes, 30.0f);
        AppendFloat(bytes, 0.75f);

        bytes.insert(bytes.end(), texture.begin(), texture.end());
        return bytes;
    }

    Bytes RawTexture()
    {
        Bytes bytes;
        for (u32 i = 0; i < 128 * 128; i++) AppendU16(bytes, i & 0x7FFF);

        return bytes;
    }

    // Copy 3 pixels, repeat 16381 pixels of 0x1234.
    Bytes PackedTexture()
    {
        Bytes data;
        AppendU16(data, 0x10000 - 3);
        AppendU16(data, 7);
        AppendU16(data, 8);
        AppendU16(data, 9);
        AppendU16(data, 16381);
        AppendU16(data, 0x1234);

        Bytes bytes;
        AppendU32(bytes, static_cast<u32>(data.size()));
        bytes.insert(bytes.end(), data.begin(), data.end());
        return bytes;
    }

    Storage::IcnModel model;
    u16 pixels[Storage::ICN_TEXTURE_PIXELS];

    Storage::IcnResult ParseIcnBytes(const Bytes& bytes)
    {
        return Storage::ParseIcn(std::span<const u8>(bytes), model, std::span<u16>(pixels));
    }

    void TestIcnValid()
    {
        Bytes bytes = MakeIcn(2, 0x07, RawTexture());
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK);
        CHECK(model.ShapeCount == 2 && model.VertexCount == 3 && model.HasTexture && !model.IsTextureCompressed);
        CHECK(model.PositionAt(0, 1).X == 10 && model.PositionAt(1, 1).X == 11 && model.PositionAt(0, 1).Y == -1);
        CHECK(model.Normals[2].X == 102 && model.Normals[2].W == 105);
        CHECK(model.Uvs[1].U == 0x1001 && model.Uvs[1].V == 0x0800);
        CHECK(model.Colours[1].R == 1 && model.Colours[1].A == 0x80);
        CHECK(model.FrameCount == 1 && model.KeyCount == 2 && model.Frames[0].KeyCount == 2);
        CHECK(model.Keys[1].Time == 30.0f && model.Keys[1].Value == 0.75f && model.AnimationSpeed == 1.0f);
        CHECK(pixels[0] == 0 && pixels[5] == 5 && pixels[16383] == (16383 & 0x7FFF));

        bytes = MakeIcn(1, 0x0F, PackedTexture());
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK && model.IsTextureCompressed);
        CHECK(pixels[0] == 7 && pixels[2] == 9 && pixels[3] == 0x1234 && pixels[16383] == 0x1234);

        bytes = MakeIcn(1, 0x03, Bytes());
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK && !model.HasTexture);

        bytes = MakeIcn(1, 0x07, RawTexture());
        CHECK(Storage::ParseIcn(std::span<const u8>(bytes), model, std::span<u16>()) == Storage::IcnResult::OK);

        u16 small[10];
        CHECK(Storage::ParseIcn(std::span<const u8>(bytes), model, std::span<u16>(small)) ==
              Storage::IcnResult::TEXTURE_BUFFER_TOO_SMALL);
    }

    void TestIcnLarge()
    {
        const u32 limit = Storage::ICN_MAX_VERTICES;

        Bytes bytes = MakeIcn(2, 0x07, RawTexture(), limit);
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK && model.VertexCount == limit && model.ShapeCount == 2);
        CHECK(model.PositionAt(1, limit - 1).X == static_cast<i16>((limit - 1) * 10 + 1));
        CHECK(model.Normals[limit - 1].X == 100 + static_cast<i16>((limit - 1) & 0xFFFF));
        CHECK(model.Colours[limit - 1].R == static_cast<u8>(limit - 1));
        CHECK(model.Uvs[limit - 1].U == 0x1000 + (limit - 1));
        CHECK(model.FrameCount == 1 && model.KeyCount == 2 && pixels[16383] == (16383 & 0x7FFF));

        bytes = MakeIcn(1, 0x03, Bytes(), 3);
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK && model.VertexCount == 3);
        CHECK(model.VertexCapacity >= limit);

        bytes = MakeIcn(2, 0x07, RawTexture(), limit + 3);
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::TOO_MANY_VERTICES);

        bytes = MakeIcn(1, 0x03, Bytes(), 1500);
        CHECK(ParseIcnBytes(bytes) == Storage::IcnResult::OK && model.VertexCount == 1500);

        Storage::IcnModel fresh;
        CHECK(Storage::ParseIcn(std::span<const u8>(bytes), fresh, std::span<u16>(pixels)) == Storage::IcnResult::OK);
        CHECK(fresh.VertexCapacity == 1500 && fresh.PositionCapacity == 1500);
    }

    void TestIcnTruncated()
    {
        const Bytes raw = MakeIcn(2, 0x07, RawTexture());
        const Bytes packed = MakeIcn(1, 0x0F, PackedTexture());

        for (usize size = 0; size < raw.size(); size++)
        {
            const Bytes cut(raw.begin(), raw.begin() + static_cast<long>(size));
            CHECK(ParseIcnBytes(cut) != Storage::IcnResult::OK);
        }

        for (usize size = 0; size < packed.size(); size++)
        {
            const Bytes cut(packed.begin(), packed.begin() + static_cast<long>(size));
            CHECK(ParseIcnBytes(cut) != Storage::IcnResult::OK);
        }
    }

    void TestIcnHostile()
    {
        Bytes bytes = MakeIcn(1, 0x03, Bytes());

        Bytes bad = bytes;
        PutU32(bad, 0, 0x12345678);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_MAGIC);

        bad = bytes;
        PutU32(bad, 16, 0xFFFFFFFFu);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_COUNT || ParseIcnBytes(bad) == Storage::IcnResult::TOO_MANY_VERTICES);

        bad = bytes;
        PutU32(bad, 16, Storage::ICN_MAX_VERTICES + 3);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::TOO_MANY_VERTICES);

        bad = bytes;
        PutU32(bad, 16, Storage::ICN_MAX_VERTICES);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::TOO_SHORT);

        bad = bytes;
        PutU32(bad, 16, 0);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_COUNT);

        bad = bytes;
        PutU32(bad, 16, 4);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_COUNT);

        bad = bytes;
        PutU32(bad, 4, 0xFFFFFFFFu);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::TOO_MANY_SHAPES);

        bad = bytes;
        PutU32(bad, 4, 0);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_COUNT);

        const usize animation = 20 + 3 * (8 + 8 + 4 + 4);

        bad = bytes;
        PutU32(bad, animation + 16, 0xFFFFFFFFu);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_ANIMATION);

        bad = bytes;
        PutU32(bad, animation + 24, 0xFFFFFFFFu);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_ANIMATION);

        bad = bytes;
        PutU32(bad, animation + 20, 5);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_ANIMATION);

        bad = bytes;
        PutFloat(bad, animation + 28, std::nanf(""));
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_ANIMATION);

        bad = bytes;
        PutU32(bad, animation, 7);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_ANIMATION);
    }

    void TestIcnHostileTexture()
    {
        Bytes packed = PackedTexture();

        Bytes bad = MakeIcn(1, 0x0F, packed);
        PutU32(bad, bad.size() - packed.size(), 0xFFFFFFFFu);
        CHECK(ParseIcnBytes(bad) == Storage::IcnResult::BAD_TEXTURE);

        Bytes overrun;
        AppendU16(overrun, 0x7FFF);
        AppendU16(overrun, 1);
        Bytes withSize;
        AppendU32(withSize, static_cast<u32>(overrun.size()));
        withSize.insert(withSize.end(), overrun.begin(), overrun.end());
        CHECK(ParseIcnBytes(MakeIcn(1, 0x0F, withSize)) == Storage::IcnResult::BAD_TEXTURE);

        Bytes zeroRun;
        AppendU16(zeroRun, 0);
        AppendU16(zeroRun, 1);
        withSize.clear();
        AppendU32(withSize, static_cast<u32>(zeroRun.size()));
        withSize.insert(withSize.end(), zeroRun.begin(), zeroRun.end());
        CHECK(ParseIcnBytes(MakeIcn(1, 0x0F, withSize)) == Storage::IcnResult::BAD_TEXTURE);

        Bytes copyPastEnd;
        AppendU16(copyPastEnd, 0xFF00);
        AppendU16(copyPastEnd, 1);
        withSize.clear();
        AppendU32(withSize, static_cast<u32>(copyPastEnd.size()));
        withSize.insert(withSize.end(), copyPastEnd.begin(), copyPastEnd.end());
        CHECK(ParseIcnBytes(MakeIcn(1, 0x0F, withSize)) == Storage::IcnResult::BAD_TEXTURE);

        Bytes shortPacked = packed;
        PutU32(shortPacked, 0, 4);
        CHECK(ParseIcnBytes(MakeIcn(1, 0x0F, shortPacked)) == Storage::IcnResult::BAD_TEXTURE);
    }

    void TestWalkRules()
    {
        CHECK(Storage::IsSkippedFolder("System Volume Information", 0));
        CHECK(Storage::IsSkippedFolder("system volume information", 2));
        CHECK(Storage::IsSkippedFolder("$RECYCLE.BIN", 1));
        CHECK(Storage::IsSkippedFolder(".Trashes", 1));
        CHECK(Storage::IsSkippedFolder(".Trash-1000", 0));
        CHECK(Storage::IsSkippedFolder(".Spotlight-V100", 0));
        CHECK(Storage::IsSkippedFolder(".fseventsd", 0));

        const char* const opl[] = {"DVD", "CD", "ART", "CFG", "CHT", "VMC", "THM", "LNG"};
        for (const char* const name : opl)
        {
            CHECK(Storage::IsSkippedFolder(name, 0));
            CHECK(!Storage::IsSkippedFolder(name, 1));
        }

        CHECK(!Storage::IsSkippedFolder("APPS", 0));
        CHECK(!Storage::IsSkippedFolder("Trash", 0));
        CHECK(!Storage::IsSkippedFolder(".Trash", 0));
        CHECK(!Storage::IsSkippedFolder("CDX", 0));
        CHECK(Storage::IsSameName("apps", "APPS") && !Storage::IsSameName("app", "APPS"));
    }

    void TestLaunchArgs()
    {
        static Launch::LaunchArgs args;

        CHECK(Launch::ParseLaunchArgs("a\nb c\r\n\n\nd", args) == Launch::LaunchArgsResult::OK);
        CHECK(args.Count == 3 && std::strcmp(args.Pointers[0], "a") == 0 && std::strcmp(args.Pointers[1], "b c") == 0 &&
              std::strcmp(args.Pointers[2], "d") == 0 && args.Pointers[3] == nullptr);

        CHECK(Launch::ParseLaunchArgs("", args) == Launch::LaunchArgsResult::OK && args.Count == 0);
        CHECK(Launch::ParseLaunchArgs("\r\n\r\n", args) == Launch::LaunchArgsResult::OK && args.Count == 0);

        std::string twelve;
        for (u32 i = 0; i < 12; i++) twelve += "x\n";
        CHECK(Launch::ParseLaunchArgs(twelve, args) == Launch::LaunchArgsResult::OK && args.Count == 12);
        CHECK(Launch::ParseLaunchArgs(twelve + "y\n", args) == Launch::LaunchArgsResult::TOO_MANY && args.Count == 0 &&
              args.Pointers[0] == nullptr);

        CHECK(Launch::ParseLaunchArgs(std::string(255, 'a'), args) == Launch::LaunchArgsResult::OK);
        CHECK(std::strlen(args.Pointers[0]) == 255);
        CHECK(Launch::ParseLaunchArgs(std::string(256, 'a'), args) == Launch::LaunchArgsResult::TOO_LONG && args.Count == 0);

        const std::string withNul("ab\0cd", 5);
        CHECK(Launch::ParseLaunchArgs(withNul, args) == Launch::LaunchArgsResult::BAD_CHARACTER);
    }

    void TestLoaderPayload()
    {
        static Launch::LaunchArgs args;

        CHECK(Launch::ParseLaunchArgs("", args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(255, args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(256, args) == Launch::LaunchArgsResult::TOO_BIG);

        CHECK(Launch::ParseLaunchArgs("abc\nde", args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(248, args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(249, args) == Launch::LaunchArgsResult::TOO_BIG);

        const std::string longPaths = std::string(100, 'a') + "\n" + std::string(100, 'b');
        CHECK(Launch::ParseLaunchArgs(longPaths, args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(53, args) == Launch::LaunchArgsResult::OK);
        CHECK(Launch::CheckLoaderPayload(54, args) == Launch::LaunchArgsResult::TOO_BIG);
    }

    void TestIconTitleAscii()
    {
        Storage::IconSys icon;
        Bytes bytes = MakeIconSys();
        const u8 fullWidth[] = {0x82, 0x6E, 0x82, 0x6F, 0x82, 0x6B, 0x81, 0x40, 0x82, 0x50, 0x81, 0x7C};

        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, fullWidth, sizeof(fullWidth));
        PutU16(bytes, 6, 0);

        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(!icon.HasLineBreak);
        CHECK(Storage::TitleAsAscii(icon).View() == "OPL 1-");

        const u8 plain[] = {'O', 'P', 'L'};
        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, plain, sizeof(plain));
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(!icon.HasLineBreak && Storage::TitleAsOneLine(icon).View() == "OPL");

        const u8 mixed[] = {'A', 0x82, 0xA0, 0x82, 0xA2, 'B', 0x81, 0x75, 'C', 0x81, 0x76};
        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, mixed, sizeof(mixed));
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(Storage::TitleAsAscii(icon).View() == "A??B[C]");

        const u8 spaces[] = {0x81, 0x40, 'X', ' ', 0x81, 0x40};
        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, spaces, sizeof(spaces));
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(Storage::TitleAsAscii(icon).View() == "X");

        const u8 twoLines[] = {'A', 'B', 'C', 'D'};
        std::memset(bytes.data() + 192, 0, 68);
        std::memcpy(bytes.data() + 192, twoLines, sizeof(twoLines));
        PutU16(bytes, 6, 2);
        CHECK(ParseSys(bytes, icon) == Storage::IconSysResult::OK);
        CHECK(Storage::TitleAsAscii(icon).View() == "AB CD");
    }
}

int main()
{
    TestShiftJis();
    TestIconSys();
    TestTitleBreak();
    TestIconSysHostile();
    TestIcnValid();
    TestIcnLarge();
    TestIcnTruncated();
    TestIcnHostile();
    TestIcnHostileTexture();
    TestWalkRules();
    TestLaunchArgs();
    TestLoaderPayload();
    TestIconTitleAscii();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
