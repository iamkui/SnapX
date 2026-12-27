#ifndef SNAPX_PRESENTATION_SCREENSHOTTOOLBARPRESENTATIONSTATEFACTORY_H
#define SNAPX_PRESENTATION_SCREENSHOTTOOLBARPRESENTATIONSTATEFACTORY_H

#include "snapx/presentation/screenshottoolbarpresenter.h"

class ScreenshotInteractionState;
class ScreenshotSelectionModel;

[[nodiscard]] ScreenshotToolbarPresentationState
makeScreenshotToolbarPresentationState(const ScreenshotInteractionState& interaction,
                                       const ScreenshotSelectionModel& selection);

#endif // SNAPX_PRESENTATION_SCREENSHOTTOOLBARPRESENTATIONSTATEFACTORY_H
