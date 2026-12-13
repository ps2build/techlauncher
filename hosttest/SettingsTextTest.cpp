#include "Storage/ConfigText.h"
#include "Storage/SettingsText.h"

#include <cstdio>
#include <string>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what)
    {
        if (condition) return;

        std::printf("FAIL: %s\n", what);
        failures++;
    }

    std::string Build(const std::string& original, const Storage::Settings& settings)
    {
        Storage::ConfigText text;
        const bool fits = Storage::BuildSettingsText(original, settings, text);

        Check(fits, "text fits");
        return std::string(text.View());
    }

    Storage::Settings Make(const Storage::ColourSet colours, const Storage::MotionMode motion)
    {
        Storage::Settings settings;
        settings.Colours = colours;
        settings.Motion = motion;
        return settings;
    }

    void ParseTests()
    {
        const Storage::Settings none = Storage::ParseConfigSettings("");
        Check(none == Storage::Settings{}, "empty text gives the defaults");

        const Storage::Settings both = Storage::ParseConfigSettings("pin=mc0:/A.ELF\ncolours=cobalt\nmotion=reduced\n");
        Check(both.Colours == Storage::ColourSet::COBALT, "colours cobalt");
        Check(both.Motion == Storage::MotionMode::REDUCED, "motion reduced");

        const Storage::Settings bad = Storage::ParseConfigSettings("colours=pink\nmotion=\n");
        Check(bad == Storage::Settings{}, "unknown values give the defaults");

        const Storage::Settings twice = Storage::ParseConfigSettings("colours=ice\r\ncolours=cobalt\r\n");
        Check(twice.Colours == Storage::ColourSet::ICE, "first line counts");

        const Storage::Settings last = Storage::ParseConfigSettings("motion=reduced");
        Check(last.Motion == Storage::MotionMode::REDUCED, "last line without line end");

        const Storage::Settings prefix = Storage::ParseConfigSettings("xcolours=ice\n colours=ice\ncolour=ice\n");
        Check(prefix == Storage::Settings{}, "other keys are not settings");

        const Storage::Settings swapped = Storage::ParseConfigSettings("confirm=swapped\n");
        Check(swapped.Confirm == Storage::ConfirmMode::SWAPPED, "confirm swapped");
        Check(Storage::ParseConfigSettings("confirm=maybe\n") == Storage::Settings{}, "unknown confirm value");
    }

    void BuildTests()
    {
        const Storage::Settings reduced = Make(Storage::ColourSet::STEEL, Storage::MotionMode::REDUCED);

        Check(Build("", Storage::Settings{}).empty(), "defaults add no line");
        Check(Build("", reduced) == "motion=reduced\n", "non-default is added");
        Check(Build("pin=mc0:/A.ELF\n", reduced) == "pin=mc0:/A.ELF\nmotion=reduced\n", "added after the pins");
        Check(Build("pin=mc0:/A.ELF", reduced) == "pin=mc0:/A.ELF\nmotion=reduced\n", "last line gets an end first");
        Check(Build("a\r\nb\r\n", reduced) == "a\r\nb\r\nmotion=reduced\r\n", "CRLF is kept");

        const Storage::Settings ice = Make(Storage::ColourSet::ICE, Storage::MotionMode::FULL);
        Check(Build("colours=cobalt\nx=1\n", ice) == "colours=ice\nx=1\n", "line replaced in place");
        Check(Build("colours=ice\nx=1\n", ice) == "colours=ice\nx=1\n", "line that is right stays");
        Check(Build("x=1\ncolours=ice\ncolours=cobalt\nmotion=full\n", ice) == "x=1\ncolours=ice\nmotion=full\n",
              "duplicate lines are removed");
        Check(Build("colours=ice\n", Storage::Settings{}) == "colours=steel\n", "line goes back to the default");
        Check(Build("colours=ice", Storage::Settings{}) == "colours=steel", "no line end stays no line end");
        Storage::Settings swapped;
        swapped.Confirm = Storage::ConfirmMode::SWAPPED;
        Check(Build("", swapped) == "confirm=swapped\n", "confirm is added");
        Check(Build("confirm=swapped\n", Storage::Settings{}) == "confirm=region\n", "confirm goes back");

        Check(Build("shape=720p\nfuture=1\n# note\n", reduced) == "shape=720p\nfuture=1\n# note\nmotion=reduced\n",
              "unknown keys and comments survive");

        Storage::Settings video;
        video.Video = Gs::VideoModeId::ED_480P;
        Check(Build("", video) == "video=480p\n", "video is added");
        Check(Build("video=720p\n", video) == "video=480p\n", "video is replaced");
        Check(Build("video=480p\n", Storage::Settings{}) == "video=480i\n", "video goes back");
        Check(Build("", Storage::Settings{}).empty(), "default video adds no line");

        Storage::Settings hd720;
        hd720.Video = Gs::VideoModeId::HD_720P;
        Check(Build("", hd720) == "video=720p\n", "720p is added");
        Check(Storage::ParseConfigSettings("video=480i\n") == Storage::Settings{}, "480i is the default");

        Storage::Settings still;
        still.IconAnimation = Storage::IconAnimationMode::OFF;
        Check(Build("", still) == "iconanimation=off\n", "icon animation off is added");
        Check(Build("iconanimation=off\n", Storage::Settings{}) == "iconanimation=on\n", "icon animation goes back");
        Check(Build("iconanimation=on\n", still) == "iconanimation=off\n", "icon animation is replaced");
        Check(Storage::ParseConfigSettings("iconanimation=off\n") == still, "icon animation off is read");
        Check(Storage::ParseConfigSettings("iconanimation=blink\n") == Storage::Settings{}, "unknown icon animation");
        Check(Storage::ParseConfigSettings("iconanimation=off\nvideo=480p\n").Video == Gs::VideoModeId::ED_480P,
              "icon animation and video are separate");

        Storage::Settings hd1080;
        hd1080.Video = Gs::VideoModeId::HD_1080I;
        Check(Build("", hd1080) == "video=1080i\n", "1080i is added");
        Check(Storage::ParseConfigSettings("video=1080i\n").Video == Gs::VideoModeId::HD_1080I, "video 1080i");
        Check(Storage::ParseConfigSettings("").Video == Gs::VideoModeId::SD_480I, "no line gives 480i");
        Check(Storage::ParseConfigSettings("video=576i\n").Video == Gs::VideoModeId::SD_576I, "video 576i");
        Check(Storage::ParseConfigSettings("video=480i\n").Video == Gs::VideoModeId::SD_480I, "video 480i");
        Check(Storage::ParseConfigSettings("video=720p\n").Video == Gs::VideoModeId::HD_720P, "video 720p");
        Check(Storage::ParseConfigSettings("video=vga\n").Video == Gs::VideoModeId::SD_480I, "unknown video");

        Storage::Settings sorted;
        sorted.FilesSort = Storage::SortMode::SIZE;
        Check(Build("", sorted) == "sort=size\n", "sort size is added");
        Check(Build("sort=title\nx=1\n", sorted) == "sort=size\nx=1\n", "sort is replaced");
        Check(Build("sort=size\n", Storage::Settings{}) == "sort=name\n", "sort goes back");
        Check(Build("", Storage::Settings{}).empty(), "default sort adds no line");
        Check(Storage::ParseConfigSettings("sort=size\n") == sorted, "sort size is read");
        Check(Storage::ParseConfigSettings("sort=changed\n").FilesSort == Storage::SortMode::CHANGED, "sort changed");
        Check(Storage::ParseConfigSettings("sort=title\n").FilesSort == Storage::SortMode::TITLE, "sort title");
        Check(Storage::ParseConfigSettings("sort=date\n") == Storage::Settings{}, "unknown sort");
        Check(Storage::ParseConfigSettings("sort=title\nsort=size\n").FilesSort == Storage::SortMode::TITLE,
              "first sort line counts");
        Check(Storage::ParseConfigSettings("sort=size\nvideo=480p\n").Video == Gs::VideoModeId::ED_480P,
              "sort and video are separate");
    }

    void PinsAndSettingsTests()
    {
        Storage::PinFiles pins;
        pins.Files[0].Assign("mc0:/A.ELF");
        pins.Count = 1;

        const Storage::Settings settings = Make(Storage::ColourSet::GUNMETAL, Storage::MotionMode::REDUCED);
        const std::string original = "colours=ice\npin=mc0:/OLD.ELF\nunknown=7\nmotion=full\n";

        Storage::ConfigText pinText;
        Storage::ConfigText finalText;
        Check(Storage::BuildConfigText(original, pins, pinText), "pins fit");
        Check(Storage::BuildSettingsText(pinText.View(), settings, finalText), "settings fit");
        Check(std::string(finalText.View()) == "colours=gunmetal\npin=mc0:/A.ELF\nunknown=7\nmotion=reduced\n",
              "pins and settings together");

        Storage::PinFiles reread;
        Storage::ParseConfigPins(finalText.View(), reread);
        Check(reread.Count == 1, "pin survives");
        Check(Storage::ParseConfigSettings(finalText.View()) == settings, "settings survive");

        Storage::ConfigText again;
        Check(Storage::BuildSettingsText(finalText.View(), settings, again), "again fits");
        Check(again.View() == finalText.View(), "second pass changes nothing");
    }

    Storage::Settings WithPosition(const i32 x, const i32 y)
    {
        Storage::Settings settings;
        settings.Position = {x, y};
        return settings;
    }

    void PositionTests()
    {
        Check(Build("", WithPosition(0, 0)).empty(), "default position adds no line");
        Check(Build("", WithPosition(3, -4)) == "position=3,-4\n", "position is added");
        Check(Build("position=3,-4\n", WithPosition(-32, 32)) == "position=-32,32\n", "position is replaced");
        Check(Build("position=3,-4\n", WithPosition(0, 0)) == "position=0,0\n", "position goes back");
        Check(Build("position=1,1\nposition=2,2\n", WithPosition(1, 1)) == "position=1,1\n", "second line is removed");
        Check(Build("pin=a\r\nposition=1,1\r\n", WithPosition(2, 1)) == "pin=a\r\nposition=2,1\r\n",
              "line end is kept");
        Check(Build("pin=a", WithPosition(1, 2)) == "pin=a\nposition=1,2\n", "line is added after a last line");

        Check(Storage::ParseConfigSettings("position=3,-4\n") == WithPosition(3, -4), "position is read");
        Check(Storage::ParseConfigSettings("position=-32,32") == WithPosition(-32, 32), "limits are read");
        Check(Storage::ParseConfigSettings("position=0,0\n") == Storage::Settings{}, "zero position");
        Check(Storage::ParseConfigSettings("position=33,0\n") == Storage::Settings{}, "x above the limit");
        Check(Storage::ParseConfigSettings("position=0,-33\n") == Storage::Settings{}, "y below the limit");
        Check(Storage::ParseConfigSettings("position=5,99999\n") == Storage::Settings{}, "long number");
        Check(Storage::ParseConfigSettings("position=5\n") == Storage::Settings{}, "one number");
        Check(Storage::ParseConfigSettings("position=5,\n") == Storage::Settings{}, "no second number");
        Check(Storage::ParseConfigSettings("position=a,b\n") == Storage::Settings{}, "letters");
        Check(Storage::ParseConfigSettings("position=1,2,3\n") == Storage::Settings{}, "three numbers");
        Check(Storage::ParseConfigSettings("position=1, 2\n") == Storage::Settings{}, "space");
        Check(Storage::ParseConfigSettings("position=+1,2\n") == Storage::Settings{}, "plus sign");
        Check(Storage::ParseConfigSettings("position=\n") == Storage::Settings{}, "empty value");
        Check(Storage::ParseConfigSettings("position=1,1\nposition=2,2\n") == WithPosition(1, 1), "first line counts");
        Check(Storage::ParseConfigSettings("position=x\nposition=2,2\n") == Storage::Settings{},
              "bad first line counts");
        Check(Build("position=99,0\n", Storage::Settings{}) == "position=0,0\n", "bad line is rewritten");

        Storage::Settings all = WithPosition(-7, 12);
        all.Colours = Storage::ColourSet::ICE;
        all.IconAnimation = Storage::IconAnimationMode::OFF;
        Check(Storage::ParseConfigSettings(Build("", all)) == all, "position and other settings round trip");
    }

    void LimitTest()
    {
        std::string big(Storage::MAX_CONFIG_BYTES, 'x');
        Storage::ConfigText text;

        const bool fits =
            Storage::BuildSettingsText(big, Make(Storage::ColourSet::ICE, Storage::MotionMode::FULL), text);
        Check(!fits, "a full text reports that it does not fit");
    }
}

int main()
{
    ParseTests();
    BuildTests();
    PinsAndSettingsTests();
    PositionTests();
    LimitTest();

    std::printf(failures == 0 ? "All tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
