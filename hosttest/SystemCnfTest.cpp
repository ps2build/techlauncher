#include "Launch/SystemCnf.h"

#include <cstdio>
#include <string>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const what)
    {
        checks++;
        if (condition) return;

        std::printf("FAIL: %s\n", what);
        failures++;
    }

    bool Is(const Launch::DiscBoot& boot, const Launch::DiscBootKind kind, const std::string_view program)
    {
        return boot.Kind == kind && boot.Program.View() == program;
    }

    void Tests()
    {
        using Launch::DiscBootKind;
        using Launch::ParseSystemCnf;

        const std::string ps2 = "BOOT2 = cdrom0:\\SLUS_200.62;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n";
        Check(Is(ParseSystemCnf(ps2), DiscBootKind::PS2, "cdrom0:\\SLUS_200.62;1"), "PS2 disc with CRLF");

        const std::string ps1 = "BOOT = cdrom:\\SCUS_944.26;1\nTCB = 4\nEVENT = 10\nSTACK = 801FFFF0\n";
        Check(Is(ParseSystemCnf(ps1), DiscBootKind::PS1, "cdrom:\\SCUS_944.26;1"), "PS1 disc");

        Check(Is(ParseSystemCnf("boot2=cdrom0:\\A.ELF;1"), DiscBootKind::PS2, "cdrom0:\\A.ELF;1"), "lower case key");
        Check(Is(ParseSystemCnf("\tBOOT2\t=\tcdrom0:\\B;1\t"), DiscBootKind::PS2, "cdrom0:\\B;1"), "tabs");
        Check(Is(ParseSystemCnf("BOOT = x\nBOOT2 = y\n"), DiscBootKind::PS2, "y"), "BOOT2 wins over BOOT");
        Check(Is(ParseSystemCnf("BOOT2 = a\nBOOT2 = b\n"), DiscBootKind::PS2, "a"), "first line counts");
        Check(Is(ParseSystemCnf("BOOT2 =\nBOOT = c\n"), DiscBootKind::PS1, "c"), "empty BOOT2 falls back");
        Check(Is(ParseSystemCnf("BOOT2X = a\nXBOOT = b\n"), DiscBootKind::NONE, ""), "similar keys");
        Check(Is(ParseSystemCnf("BOOT2 cdrom0:\\A;1\n"), DiscBootKind::NONE, ""), "no equals sign");
        Check(ParseSystemCnf("").Kind == DiscBootKind::NONE, "empty text");
        Check(ParseSystemCnf("BOOT2 = " + std::string(200, 'x')).Kind == DiscBootKind::NONE, "program too long");

        using Launch::TitleIdOf;
        Check(TitleIdOf("cdrom0:\\SLUS_200.62;1").View() == "SLUS-20062", "PS2 title ID");
        Check(TitleIdOf("cdrom:\\SCES_017.63;1").View() == "SCES-01763", "PS1 title ID");
        Check(TitleIdOf("cdrom0:\\DATA\\SLPM_123.45;1").View() == "SLPM-12345", "title ID in a folder");
        Check(TitleIdOf("cdrom:PSX.EXE;1").View() == "PSX.EXE", "other name");
        Check(TitleIdOf("cdrom0:\\APPS\\HELLO.ELF;1").View() == "HELLO.ELF", "ELF name");
        Check(TitleIdOf("cdrom0:\\SLUS_20.062;1").View() == "SLUS_20.062", "wrong form");
        Check(TitleIdOf("").IsEmpty(), "empty path");
    }
}

int main()
{
    Tests();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
