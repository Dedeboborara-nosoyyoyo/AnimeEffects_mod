#ifndef CTRL_FFDEDITOR_H
#define CTRL_FFDEDITOR_H

#include <QScopedPointer>
#include <QPolygonF>
#include "util/Signaler.h"
#include "util/Circle.h"
#include "core/Project.h"
#include "core/ObjectNode.h"
#include "core/RenderInfo.h"
#include "core/CameraInfo.h"
#include "core/AbstractCursor.h"
#include "core/LayerMesh.h"
#include "ctrl/IEditor.h"
#include "ctrl/DriverResources.h"
#include "ctrl/FFDParam.h"
#include "ctrl/UILogger.h"
#include "ctrl/ffd/ffd_Target.h"
#include "ctrl/ffd/ffd_IMode.h"
#include "ctrl/ffd/ffd_MaskMode.h"

namespace ctrl {

class FFDEditor: public IEditor {
public:
    FFDEditor(core::Project& aProject, DriverResources& aDriverResources, UILogger& aUILogger);
    ~FFDEditor();

    virtual bool setTarget(core::ObjectNode* aTarget);

    void updateParam(const FFDParam& aParam);
    void prepareForContextChange(const QString& aReason);
    bool canAdjustBrushRadius() const;
    void setBrushRadiusAdjustmentActive(bool aIsActive);
    virtual bool updateCursor(const core::CameraInfo& aCamera, const core::AbstractCursor& aCursor);
    virtual void updateEvent(EventType);

    virtual void renderQt(const core::RenderInfo& aInfo, QPainter& aPainter);

    util::Signaler<void(bool)> onTransformStateChanged;

private:
    core::LayerMesh* getCurrentAreaMesh(core::ObjectNode& aNode) const;
    bool resetCurrentTarget(QString* aMessage = nullptr);
    void updateTargetsKeys();
    void createMode();
    void clearMask();
    void finalize();
    void resolvePendingTransform(const QString& aReason);

    core::Project& mProject;
    DriverResources& mDriverResources;
    UILogger& mUILogger;
    FFDParam mParam;
    QScopedPointer<ffd::IMode> mCurrent;
    ffd::MaskMode* mMaskMode;
    QPolygonF mMaskPolygon;

    // target info
    core::ObjectNode* mRootTarget;
    ffd::Targets mTargets;
};

} // namespace ctrl

#endif // CTRL_FFDEDITOR_H
