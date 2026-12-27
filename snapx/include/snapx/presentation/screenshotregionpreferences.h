#pragma once

#include "snapx/image/screenshotregiongeometry.h"
#include "snapx/storage/applicationstorage.h"
#include "snapx/storage/configurationstore.h"

inline ScreenshotRegionType screenshotRegionPreference() {
    auto& storage = snow_shot::storage::ApplicationStorage::instance();
    if (!storage.isInitialized())
        return ScreenshotRegionType::Rectangle;
    return screenshotRegionTypeFromId(storage.configuration()
                                          .value(QStringLiteral("screenshot_selection/region_type"))
                                          .toString());
}

inline void setScreenshotRegionPreference(ScreenshotRegionType type) {
    auto& storage = snow_shot::storage::ApplicationStorage::instance();
    if (storage.isInitialized()) {
        static_cast<void>(storage.configuration().setValue(
            QStringLiteral("screenshot_selection/region_type"), screenshotRegionTypeId(type)));
    }
}
