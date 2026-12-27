#ifndef SNAPX_SELECTIONTRANSITIONANIMATION_H
#define SNAPX_SELECTIONTRANSITIONANIMATION_H

namespace snow_shot {

enum class SelectionTransitionAnimation {
    Disabled = 0,
    Soft = 32,
    Fast = 72,
};

[[nodiscard]] constexpr SelectionTransitionAnimation
normalizedSelectionTransitionAnimation(SelectionTransitionAnimation animation) {
    switch (animation) {
    case SelectionTransitionAnimation::Disabled:
    case SelectionTransitionAnimation::Soft:
    case SelectionTransitionAnimation::Fast:
        return animation;
    }
    return SelectionTransitionAnimation::Soft;
}

} // namespace snow_shot

#endif // SNAPX_SELECTIONTRANSITIONANIMATION_H
