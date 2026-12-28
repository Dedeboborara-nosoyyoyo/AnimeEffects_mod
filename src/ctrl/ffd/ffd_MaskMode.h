#ifndef CTRL_FFD_MASKMODE_H
#define CTRL_FFD_MASKMODE_H

#include <QPolygonF>
#include <functional>
#include <QVector>
#include "core/Project.h"
#include "ctrl/ffd/ffd_IMode.h"
#include "ctrl/ffd/ffd_Target.h"

namespace ctrl {
namespace ffd {

    class MaskMode: public IMode {
    public:
        MaskMode(
            core::Project& aProject, Targets& aTargets, const FFDParam& aParam, QPolygonF& aMaskPolygon,
            const std::function<void(bool)>& aOnTransformStateChanged
        );
        virtual void updateParam(const FFDParam& aParam);
        virtual bool updateCursor(const core::CameraInfo& aCamera, const core::AbstractCursor& aCursor);
        virtual void renderQt(const core::RenderInfo& aInfo, QPainter& aPainter);
        bool beginFreeTransform(int aFrame);
        void acceptFreeTransform();
        void cancelFreeTransform();
        bool freeTransformActive() const { return mTransformActive; }
        bool suppressingEvents() const { return mSuppressEvents; }

    private:
        struct TransformTarget {
            Target* target;
            bool wasNewKey;
            QVector<gl::Vector3> originalPositions;
            QVector<QVector2D> worldPositions;
            QVector<QVector2D> xArrows;
            QVector<QVector2D> yArrows;
        };
        enum TransformDrag { TransformDrag_None, TransformDrag_Handle, TransformDrag_Pivot, TransformDrag_Rotate };

        void appendPoint(const QVector2D& aPoint);
        void finishPolygon(const core::CameraInfo& aCamera);
        void applyMask();
        void applyTransform();
        QVector2D mapTransformPoint(const QVector2D& aPoint) const;
        void finishTransform(bool aAccepted);

        core::Project& mProject;
        Targets& mTargets;
        FFDParam mParam;
        QPolygonF& mMaskPolygon;
        std::function<void(bool)> mOnTransformStateChanged;
        QPolygonF mWorkingPolygon;
        QVector2D mCursorWorldPos;
        bool mIsDrawing;
        bool mTransformActive;
        bool mSuppressEvents;
        int mTransformFrame;
        QVector<TransformTarget> mTransformTargets;
        QVector2D mFrameMin;
        QVector2D mFrameMax;
        QVector<QVector2D> mFramePoints;
        QVector2D mPivot;
        TransformDrag mTransformDrag;
        int mDraggedHandle;
        QVector2D mLastDragWorld;
    };

} // namespace ffd
} // namespace ctrl

#endif // CTRL_FFD_MASKMODE_H
