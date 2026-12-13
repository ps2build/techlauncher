#include "Storage/SettingsMerge.h"

namespace Storage
{
    u32 ChangedFields(const Settings& before, const Settings& after)
    {
        u32 fields = 0;

        if (before.Colours != after.Colours) fields |= FIELD_COLOURS;
        if (before.Motion != after.Motion) fields |= FIELD_MOTION;
        if (before.Confirm != after.Confirm) fields |= FIELD_CONFIRM;
        if (before.Video != after.Video) fields |= FIELD_VIDEO;
        if (before.IconAnimation != after.IconAnimation) fields |= FIELD_ICON_ANIMATION;
        if (before.FilesSort != after.FilesSort) fields |= FIELD_FILES_SORT;
        if (before.Position != after.Position) fields |= FIELD_PICTURE_POSITION;

        return fields;
    }

    Settings MergeLoadedSettings(const Settings& current, const Settings& loaded, const u32 changedFields)
    {
        Settings merged = loaded;

        if ((changedFields & FIELD_COLOURS) != 0) merged.Colours = current.Colours;
        if ((changedFields & FIELD_MOTION) != 0) merged.Motion = current.Motion;
        if ((changedFields & FIELD_CONFIRM) != 0) merged.Confirm = current.Confirm;
        if ((changedFields & FIELD_VIDEO) != 0) merged.Video = current.Video;
        if ((changedFields & FIELD_ICON_ANIMATION) != 0) merged.IconAnimation = current.IconAnimation;
        if ((changedFields & FIELD_FILES_SORT) != 0) merged.FilesSort = current.FilesSort;
        if ((changedFields & FIELD_PICTURE_POSITION) != 0) merged.Position = current.Position;

        return merged;
    }
}
