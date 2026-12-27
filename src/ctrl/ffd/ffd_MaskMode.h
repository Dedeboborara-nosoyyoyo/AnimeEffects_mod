#ifndef CTRL_FFD_MASKMODE_H
#define CTRL_FFD_MASKMODE_H

#include <QPolygonF>
#include "ctrl/ffd/ffd_IMode.h"
#include "ctrl/ffd/ffd_Target.h"

namespace ctrl {
namespace ffd {

    class MaskMode: public IMode {
    public:
        MaskMode(Targets& aTargets, const FFDParam& aParam, QPolygonF& aMaskPolygon);
        virtual void updateParam(const FFDParam& aParam);
        virtual bool updateCursor(const core::CameraInfo& aCamera, const core::AbstractCursor& aCursor);
        virtual void renderQt(const core::RenderInfo& aInfo, QPainter& aPainter);

    private:
        void appendPoint(const QVector2D& aPoint);
        void finishPolygon(const core::CameraInfo& aCamera);

        Targets& mTargets;
        FFDParam mParam;
        QPolygonF& mMaskPolygon;
        QPolygonF mWorkingPolygon;
        QVector2D mCursorWorldPos;
        bool mIsDrawing;
    };

} // namespace ffd
} // namespace ctrl

#endif // CTRL_FFD_MASKMODE_H
