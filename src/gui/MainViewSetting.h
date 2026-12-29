#ifndef GUI_MAINVIEWSETTING
#define GUI_MAINVIEWSETTING

#include <QColor>
#include <QSet>

namespace gui {

enum class OnionSkinBlendMode {
    Normal,
    Multiply,
    Difference
};

enum class OnionSkinMode {
    Normal,
    Fixed,
    Extremes
};

struct ExtremeOnionFrames {
    int previous;
    int next;
};

inline ExtremeOnionFrames nearestExtremeOnionFrames(const QSet<int>& aMarkers, int aCurrentFrame, int aFrameCount) {
    ExtremeOnionFrames result = {-1, -1};
    if (aFrameCount <= 1)
        return result;

    int first = aFrameCount;
    int last = -1;
    for (int frame : aMarkers) {
        if (frame < 0 || frame >= aFrameCount || frame == aCurrentFrame)
            continue;

        first = qMin(first, frame);
        last = qMax(last, frame);
        if (frame < aCurrentFrame)
            result.previous = qMax(result.previous, frame);
        else
            result.next = result.next < 0 ? frame : qMin(result.next, frame);
    }

    if (result.previous < 0)
        result.previous = last;
    if (result.next < 0 && first < aFrameCount)
        result.next = first;
    return result;
}

enum class OnionSkinScope {
    Scene,
    CurrentLayerAndDescendants
};

enum class OnionSkinOrder {
    InFront,
    BehindCurrentFrame
};

enum class TimeLinePlaybackMode {
    AllTimeline,
    Boundaries
};

enum class TimeLineNavigationMode {
    AllTimeline,
    Boundaries
};

struct TimeLineBoundarySettings {
    TimeLineBoundarySettings():
        playbackMode(TimeLinePlaybackMode::AllTimeline),
        navigationMode(TimeLineNavigationMode::AllTimeline),
        startFrame(0),
        endFrame(0),
        hasStart(false),
        hasEnd(false) {}

    TimeLinePlaybackMode playbackMode;
    TimeLineNavigationMode navigationMode;
    int startFrame;
    int endFrame;
    bool hasStart;
    bool hasEnd;
};

struct OnionSkinSettings {
    static constexpr int kMaxFramesPerSide = 6;

    OnionSkinSettings():
        enabled(false),
        previousFrameCount(1),
        nextFrameCount(1),
        previousTint(Qt::red),
        nextTint(Qt::blue),
        mode(OnionSkinMode::Normal),
        fixedPreviousFrame(-1),
        fixedNextFrame(-1),
        initialOpacity(0.30f),
        opacityFalloff(0.05f),
        blendMode(OnionSkinBlendMode::Normal),
        scope(OnionSkinScope::Scene),
        order(OnionSkinOrder::InFront) {}

    bool enabled;
    int previousFrameCount;
    int nextFrameCount;
    QColor previousTint;
    QColor nextTint;
    OnionSkinMode mode;
    int fixedPreviousFrame;
    int fixedNextFrame;
    float initialOpacity;
    float opacityFalloff;
    OnionSkinBlendMode blendMode;
    OnionSkinScope scope;
    OnionSkinOrder order;

    float opacityForDistance(int aDistance) const {
        return qBound(0.0f, initialOpacity - (aDistance - 1) * opacityFalloff, 1.0f);
    }
};

class MainViewSetting {
public:
    MainViewSetting():
        showLayerMesh(),
        cutImagesByTheFrame(),
        rotateViewACW(),
        resetRotateView(),
        rotateViewCW(),
        onionSkin() {}

    bool showLayerMesh;
    bool cutImagesByTheFrame;
    bool rotateViewACW;
    bool resetRotateView;
    bool rotateViewCW;
    OnionSkinSettings onionSkin;
};

} // namespace gui

#endif // GUI_MAINVIEWSETTING
