#include "gl/Global.h"
#include "ctrl/ffd/ffd_MaskMode.h"

namespace ctrl {
namespace ffd {

    MaskMode::MaskMode(Targets& aTargets, const FFDParam& aParam, QPolygonF& aMaskPolygon):
        mTargets(aTargets),
        mParam(aParam),
        mMaskPolygon(aMaskPolygon),
        mWorkingPolygon(),
        mCursorWorldPos(),
        mIsDrawing(false) {}

    void MaskMode::updateParam(const FFDParam& aParam) { mParam = aParam; }

    void MaskMode::appendPoint(const QVector2D& aPoint) {
        const QPointF point(aPoint.x(), aPoint.y());
        if (mWorkingPolygon.isEmpty() || mWorkingPolygon.last() != point) {
            mWorkingPolygon.append(point);
        }
        mCursorWorldPos = aPoint;
    }

    bool MaskMode::updateCursor(const core::CameraInfo& aCamera, const core::AbstractCursor& aCursor) {
        if (aCursor.emitsRightPressedEvent() && mParam.maskTool == FFDParam::MaskTool_Polygon && mIsDrawing) {
            finishPolygon(aCamera);
            return true;
        }

        if (mParam.maskTool == FFDParam::MaskTool_Freehand) {
            if (aCursor.emitsLeftPressedEvent()) {
                mWorkingPolygon.clear();
                mIsDrawing = true;
                appendPoint(aCursor.worldPos());
                return true;
            }
            if (mIsDrawing && aCursor.emitsLeftDraggedEvent()) {
                appendPoint(aCursor.worldPos());
                return true;
            }
            if (mIsDrawing && aCursor.emitsLeftReleasedEvent()) {
                appendPoint(aCursor.worldPos());
                finishPolygon(aCamera);
                return true;
            }
        } else if (mParam.maskTool == FFDParam::MaskTool_Polygon) {
            if (aCursor.emitsLeftPressedEvent()) {
                if (!mIsDrawing) {
                    mWorkingPolygon.clear();
                    mIsDrawing = true;
                }
                appendPoint(aCursor.worldPos());
                return true;
            }
            if (mIsDrawing && aCursor.eventType() == core::AbstractCursor::Event_Move) {
                mCursorWorldPos = aCursor.worldPos();
                return true;
            }
        }
        return false;
    }

    void MaskMode::finishPolygon(const core::CameraInfo&) {
        mIsDrawing = false;
        if (mWorkingPolygon.size() < 3) {
            mWorkingPolygon.clear();
            return;
        }

        gl::Global::makeCurrent();
        for (auto target : mTargets) {
            if (!target || !target->isValid()) {
                continue;
            }

            core::ObjectNode* node = target->node;
            if (!node || !node->timeLine()) {
                continue;
            }
            core::LayerMesh* mesh = target->keyOwner.getParentMesh(node);
            if (!mesh) {
                continue;
            }

            auto task = target->task.data();
            task->setType(Task::Type_MaskSelector);
            task->writeSrc(node->timeLine()->current(), target->keyOwner.key->data().positions(), *mesh, mParam);
            task->request();
            task->finish();

            const gl::Vector3* worldPositions = task->dstMesh();
            for (int i = 0; i < mesh->vertexCount(); ++i) {
                const QVector2D worldPos = worldPositions[i].pos2D();
                const bool inside = mWorkingPolygon.containsPoint(
                    QPointF(worldPos.x(), worldPos.y()), Qt::OddEvenFill
                );
                if (inside) {
                    target->deformationMask[i] =
                        mParam.maskOperation == FFDParam::MaskOperation_Add ? 0.0f : 1.0f;
                }
            }
            target->blockedVertexPositions.clear();
            for (int i = 0; i < mesh->vertexCount(); ++i) {
                if (target->deformationMask[i] <= 0.0f) {
                    target->blockedVertexPositions.append(worldPositions[i].pos2D());
                }
            }
        }

        mMaskPolygon = mWorkingPolygon;
        mWorkingPolygon.clear();
    }

    void MaskMode::renderQt(const core::RenderInfo& aInfo, QPainter& aPainter) {
        if (!mIsDrawing || mWorkingPolygon.isEmpty()) {
            return;
        }

        QPolygonF screenPolygon;
        for (const QPointF& point : mWorkingPolygon) {
            screenPolygon.append(aInfo.camera.toScreenPos(point));
        }
        if (mParam.maskTool == FFDParam::MaskTool_Polygon) {
            screenPolygon.append(aInfo.camera.toScreenPos(
                QPointF(mCursorWorldPos.x(), mCursorWorldPos.y())
            ));
        }

        aPainter.save();
        aPainter.setRenderHint(QPainter::Antialiasing, true);
        aPainter.setPen(QPen(QColor(80, 210, 255), 2.0, Qt::DashLine));
        aPainter.setBrush(Qt::NoBrush);
        aPainter.drawPolyline(screenPolygon);
        aPainter.restore();
    }

} // namespace ffd
} // namespace ctrl
