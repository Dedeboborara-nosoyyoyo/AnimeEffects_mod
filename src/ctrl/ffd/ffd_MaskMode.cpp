#include <cmath>
#include <algorithm>
#include <cstring>
#include <limits>
#include "cmnd/BasicCommands.h"
#include "cmnd/ScopedMacro.h"
#include "gl/Global.h"
#include "core/TimeLineEvent.h"
#include "core/TimeKeyType.h"
#include "ctrl/ffd/ffd_MaskMode.h"
#include "ctrl/CmndName.h"
#include "ctrl/TimeLineUtil.h"

namespace ctrl {
namespace ffd {

    namespace {
        const float kTransformEpsilon = 0.0001f;

        QVector2D rotatePoint(const QVector2D& aPoint, const QVector2D& aPivot, float aAngle) {
            const QVector2D offset = aPoint - aPivot;
            const float cosine = std::cos(aAngle);
            const float sine = std::sin(aAngle);
            return aPivot + QVector2D(
                offset.x() * cosine - offset.y() * sine,
                offset.x() * sine + offset.y() * cosine
            );
        }

        float distanceToSegment(const QVector2D& aPoint, const QVector2D& aBegin, const QVector2D& aEnd) {
            const QVector2D segment = aEnd - aBegin;
            const float lengthSquared = segment.lengthSquared();
            if (lengthSquared <= 0.0001f) {
                return (aPoint - aBegin).length();
            }
            const float ratio = std::max(
                0.0f, std::min(1.0f, QVector2D::dotProduct(aPoint - aBegin, segment) / lengthSquared)
            );
            return (aPoint - (aBegin + segment * ratio)).length();
        }
    }

    MaskMode::MaskMode(
        core::Project& aProject, Targets& aTargets, const FFDParam& aParam, QPolygonF& aMaskPolygon,
        const std::function<void(bool)>& aOnTransformStateChanged
    ):
        mProject(aProject),
        mTargets(aTargets),
        mParam(aParam),
        mMaskPolygon(aMaskPolygon),
        mOnTransformStateChanged(aOnTransformStateChanged),
        mWorkingPolygon(),
        mCursorWorldPos(),
        mIsDrawing(false),
        mTransformActive(false),
        mSuppressEvents(false),
        mTransformFrame(-1),
        mTransformTargets(),
        mFrameMin(),
        mFrameMax(),
        mFramePoints(),
        mPivot(),
        mTransformDrag(TransformDrag_None),
        mDraggedHandle(-1),
        mLastDragWorld() {}

    void MaskMode::updateParam(const FFDParam& aParam) { mParam = aParam; }

    void MaskMode::appendPoint(const QVector2D& aPoint) {
        const QPointF point(aPoint.x(), aPoint.y());
        if (mWorkingPolygon.isEmpty() || mWorkingPolygon.last() != point) {
            mWorkingPolygon.append(point);
        }
        mCursorWorldPos = aPoint;
    }

    bool MaskMode::updateCursor(const core::CameraInfo& aCamera, const core::AbstractCursor& aCursor) {
        if (mTransformActive) {
            if (aCursor.emitsLeftPressedEvent()) {
                const QVector2D screenPoint = aCursor.screenPos();
                mTransformDrag = TransformDrag_None;
                mDraggedHandle = -1;
                for (int i = 0; i < mFramePoints.size(); ++i) {
                    if ((aCamera.toScreenPos(mFramePoints[i]) - screenPoint).length() <= 9.0f) {
                        mTransformDrag = TransformDrag_Handle;
                        mDraggedHandle = i;
                        break;
                    }
                }
                if (mTransformDrag == TransformDrag_None &&
                    (aCamera.toScreenPos(mPivot) - screenPoint).length() <= 9.0f) {
                    mTransformDrag = TransformDrag_Pivot;
                }
                if (mTransformDrag == TransformDrag_None && mFramePoints.size() == 8) {
                    static const int kFrameSegments = 8;
                    for (int side = 0; side < 4 && mTransformDrag == TransformDrag_None; ++side) {
                        for (int segment = 0; segment < kFrameSegments; ++segment) {
                            const float beginRatio = static_cast<float>(segment) / kFrameSegments;
                            const float endRatio = static_cast<float>(segment + 1) / kFrameSegments;
                            const auto edgePoint = [this, side](float aRatio) {
                                if (side == 0) {
                                    return QVector2D(
                                        mFrameMin.x() + (mFrameMax.x() - mFrameMin.x()) * aRatio, mFrameMin.y()
                                    );
                                }
                                if (side == 1) {
                                    return QVector2D(
                                        mFrameMax.x(), mFrameMin.y() + (mFrameMax.y() - mFrameMin.y()) * aRatio
                                    );
                                }
                                if (side == 2) {
                                    return QVector2D(
                                        mFrameMax.x() - (mFrameMax.x() - mFrameMin.x()) * aRatio, mFrameMax.y()
                                    );
                                }
                                return QVector2D(
                                    mFrameMin.x(), mFrameMax.y() - (mFrameMax.y() - mFrameMin.y()) * aRatio
                                );
                            };
                            const QVector2D begin = aCamera.toScreenPos(mapTransformPoint(edgePoint(beginRatio)));
                            const QVector2D end = aCamera.toScreenPos(mapTransformPoint(edgePoint(endRatio)));
                            if (distanceToSegment(screenPoint, begin, end) <= 10.0f) {
                                mTransformDrag = TransformDrag_Rotate;
                                break;
                            }
                        }
                    }
                }
                mLastDragWorld = aCursor.worldPos();
                return true;
            }
            if (aCursor.emitsLeftDraggedEvent()) {
                const QVector2D worldPoint = aCursor.worldPos();
                if (mTransformDrag == TransformDrag_Handle && mDraggedHandle >= 0) {
                    mFramePoints[mDraggedHandle] = worldPoint;
                    applyTransform();
                } else if (mTransformDrag == TransformDrag_Pivot) {
                    mPivot = worldPoint;
                } else if (mTransformDrag == TransformDrag_Rotate) {
                    const QVector2D previous = mLastDragWorld - mPivot;
                    const QVector2D current = worldPoint - mPivot;
                    if (previous.lengthSquared() > kTransformEpsilon && current.lengthSquared() > kTransformEpsilon) {
                        const float angle = std::atan2(
                            previous.x() * current.y() - previous.y() * current.x(),
                            QVector2D::dotProduct(previous, current)
                        );
                        for (QVector2D& point : mFramePoints) {
                            point = rotatePoint(point, mPivot, angle);
                        }
                        applyTransform();
                    }
                }
                mLastDragWorld = worldPoint;
                return true;
            }
            if (aCursor.emitsLeftReleasedEvent()) {
                mTransformDrag = TransformDrag_None;
                mDraggedHandle = -1;
                return true;
            }
            return aCursor.eventType() == core::AbstractCursor::Event_Move;
        }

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

        applyMask();

        mMaskPolygon = mWorkingPolygon;
        mWorkingPolygon.clear();
    }

    void MaskMode::applyMask() {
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
                if (inside != mParam.maskProtectOutside) {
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

    }

    bool MaskMode::beginFreeTransform(int aFrame) {
        if (mTransformActive) {
            return false;
        }

        mTransformTargets.clear();
        bool hasFreeVertex = false;
        QVector2D minimum(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        QVector2D maximum(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
        gl::Global::makeCurrent();

        for (Target* target : mTargets) {
            if (!target || !target->isValid()) {
                continue;
            }
            core::ObjectNode* node = target->node;
            core::LayerMesh* mesh = target->keyOwner.getParentMesh(node);
            if (!node || !node->timeLine() || !mesh) {
                continue;
            }

            TransformTarget transformTarget;
            transformTarget.target = target;
            transformTarget.wasNewKey = target->keyOwner.owns();
            const int count = target->keyOwner.key->data().count();
            transformTarget.originalPositions.reserve(count);
            transformTarget.worldPositions.reserve(count);
            transformTarget.xArrows.reserve(count);
            transformTarget.yArrows.reserve(count);

            auto task = target->task.data();
            task->setType(Task::Type_MaskSelector);
            task->writeSrc(
                node->timeLine()->current(), target->keyOwner.key->data().positions(), *mesh, mParam
            );
            task->request();
            task->finish();

            for (int i = 0; i < count; ++i) {
                transformTarget.originalPositions.append(target->keyOwner.key->data().positions()[i]);
                transformTarget.worldPositions.append(task->dstMesh()[i].pos2D());
                transformTarget.xArrows.append(task->dstXArrow(i));
                transformTarget.yArrows.append(task->dstYArrow(i));
                if (target->deformationMask[i] > 0.0f) {
                    const QVector2D position = transformTarget.worldPositions.last();
                    minimum.setX(std::min(minimum.x(), position.x()));
                    minimum.setY(std::min(minimum.y(), position.y()));
                    maximum.setX(std::max(maximum.x(), position.x()));
                    maximum.setY(std::max(maximum.y(), position.y()));
                    hasFreeVertex = true;
                }
            }
            mTransformTargets.append(transformTarget);
        }

        if (!hasFreeVertex || mTransformTargets.isEmpty()) {
            mTransformTargets.clear();
            return false;
        }

        if (maximum.x() - minimum.x() < kTransformEpsilon) {
            minimum.setX(minimum.x() - 0.5f);
            maximum.setX(maximum.x() + 0.5f);
        }
        if (maximum.y() - minimum.y() < kTransformEpsilon) {
            minimum.setY(minimum.y() - 0.5f);
            maximum.setY(maximum.y() + 0.5f);
        }
        mFrameMin = minimum;
        mFrameMax = maximum;
        mFramePoints = QVector<QVector2D>()
            << QVector2D(minimum.x(), minimum.y())
            << QVector2D((minimum.x() + maximum.x()) * 0.5f, minimum.y())
            << QVector2D(maximum.x(), minimum.y())
            << QVector2D(maximum.x(), (minimum.y() + maximum.y()) * 0.5f)
            << QVector2D(maximum.x(), maximum.y())
            << QVector2D((minimum.x() + maximum.x()) * 0.5f, maximum.y())
            << QVector2D(minimum.x(), maximum.y())
            << QVector2D(minimum.x(), (minimum.y() + maximum.y()) * 0.5f);
        mPivot = (minimum + maximum) * 0.5f;
        mTransformFrame = aFrame;
        mTransformActive = true;
        if (mOnTransformStateChanged) {
            mOnTransformStateChanged(true);
        }

        bool hasNewKey = false;
        for (const TransformTarget& target : mTransformTargets) {
            hasNewKey = hasNewKey || target.wasNewKey;
        }
        if (hasNewKey) {
            mSuppressEvents = true;
            {
                cmnd::ScopedMacro macro(mProject.commandStack(), CmndName::tr("Create FFD transform keys"));
                auto notifier = new TimeLineUtil::Notifier(mProject);
                macro.grabListener(notifier);
                notifier->event().setType(core::TimeLineEvent::Type_PushKey);
                for (TransformTarget& target : mTransformTargets) {
                    if (target.wasNewKey) {
                        target.target->keyOwner.pushOwnsKey(
                            mProject.commandStack(), *target.target->node->timeLine(), mTransformFrame
                        );
                        notifier->event().pushTarget(*target.target->node, core::TimeKeyType_FFD, mTransformFrame);
                    }
                }
            }
            mSuppressEvents = false;
        }
        return true;
    }

    QVector2D MaskMode::mapTransformPoint(const QVector2D& aPoint) const {
        const float u = (aPoint.x() - mFrameMin.x()) / (mFrameMax.x() - mFrameMin.x());
        const float v = (aPoint.y() - mFrameMin.y()) / (mFrameMax.y() - mFrameMin.y());
        const auto quadratic = [](const QVector2D& aBegin, const QVector2D& aControl,
                                  const QVector2D& aEnd, float aRatio) {
            const float inverse = 1.0f - aRatio;
            return aBegin * (inverse * inverse) + aControl * (2.0f * inverse * aRatio) +
                aEnd * (aRatio * aRatio);
        };
        const QVector2D top = quadratic(mFramePoints[0], mFramePoints[1], mFramePoints[2], u);
        const QVector2D bottom = quadratic(mFramePoints[6], mFramePoints[5], mFramePoints[4], u);
        const QVector2D left = quadratic(mFramePoints[0], mFramePoints[7], mFramePoints[6], v);
        const QVector2D right = quadratic(mFramePoints[2], mFramePoints[3], mFramePoints[4], v);
        const QVector2D corners =
            mFramePoints[0] * ((1.0f - u) * (1.0f - v)) +
            mFramePoints[2] * (u * (1.0f - v)) +
            mFramePoints[6] * ((1.0f - u) * v) +
            mFramePoints[4] * (u * v);
        return top * (1.0f - v) + bottom * v + left * (1.0f - u) + right * u - corners;
    }

    void MaskMode::applyTransform() {
        if (!mTransformActive) {
            return;
        }
        gl::Global::makeCurrent();
        for (TransformTarget& transformTarget : mTransformTargets) {
            Target* target = transformTarget.target;
            if (!target || !target->keyOwner.key) {
                continue;
            }
            gl::Vector3* positions = target->keyOwner.key->data().positions();
            for (int i = 0; i < transformTarget.originalPositions.size(); ++i) {
                positions[i] = transformTarget.originalPositions[i];
                if (target->deformationMask[i] <= 0.0f) {
                    continue;
                }

                const QVector2D worldDelta =
                    mapTransformPoint(transformTarget.worldPositions[i]) - transformTarget.worldPositions[i];
                const QVector2D xArrow = transformTarget.xArrows[i];
                const QVector2D yArrow = transformTarget.yArrows[i];
                const float determinant = xArrow.x() * yArrow.y() - xArrow.y() * yArrow.x();
                if (std::abs(determinant) <= kTransformEpsilon) {
                    continue;
                }
                const QVector2D localDelta(
                    (worldDelta.x() * yArrow.y() - worldDelta.y() * yArrow.x()) / determinant,
                    (xArrow.x() * worldDelta.y() - xArrow.y() * worldDelta.x()) / determinant
                );
                positions[i] += gl::Vector3::make(localDelta.x(), localDelta.y(), 0.0f);
            }
        }

        mSuppressEvents = true;
        core::TimeLineEvent event;
        event.setType(core::TimeLineEvent::Type_ChangeKeyValue);
        for (const TransformTarget& target : mTransformTargets) {
            event.pushTarget(*target.target->node, core::TimeKeyType_FFD, mTransformFrame);
        }
        mProject.onTimeLineModified(event, false);
        mSuppressEvents = false;
    }

    void MaskMode::acceptFreeTransform() { finishTransform(true); }

    void MaskMode::cancelFreeTransform() { finishTransform(false); }

    void MaskMode::finishTransform(bool aAccepted) {
        if (!mTransformActive) {
            return;
        }
        mSuppressEvents = true;
        core::TimeLineEvent changedEvent;
        changedEvent.setType(core::TimeLineEvent::Type_ChangeKeyValue);
        core::TimeLineEvent removedEvent;
        removedEvent.setType(core::TimeLineEvent::Type_RemoveKey);
        QVector<Target*> targetsToRemove;
        QVector<Target*> acceptedTargets;
        QVector<QVector<gl::Vector3>> acceptedPositions;
        for (TransformTarget& transformTarget : mTransformTargets) {
            Target* target = transformTarget.target;
            if (!target || !target->keyOwner.key) {
                continue;
            }
            gl::Vector3* positions = target->keyOwner.key->data().positions();
            const int count = transformTarget.originalPositions.size();
            bool changed = false;
            for (int i = 0; i < count; ++i) {
                changed = changed || std::memcmp(
                    positions + i, &transformTarget.originalPositions[i], sizeof(gl::Vector3)
                ) != 0;
            }

            if (aAccepted && changed) {
                QVector<gl::Vector3> finalPositions;
                finalPositions.reserve(count);
                for (int i = 0; i < count; ++i) {
                    finalPositions.append(positions[i]);
                }
                std::memcpy(positions, transformTarget.originalPositions.constData(), sizeof(gl::Vector3) * count);
                acceptedTargets.append(target);
                acceptedPositions.append(finalPositions);
            } else if (aAccepted && transformTarget.wasNewKey) {
                targetsToRemove.append(target);
                removedEvent.pushTarget(*target->node, core::TimeKeyType_FFD, mTransformFrame);
            } else if (!aAccepted) {
                if (changed && !transformTarget.wasNewKey) {
                    changedEvent.pushTarget(*target->node, core::TimeKeyType_FFD, mTransformFrame);
                }
                std::memcpy(positions, transformTarget.originalPositions.constData(), sizeof(gl::Vector3) * count);
            }
            if (!aAccepted && transformTarget.wasNewKey) {
                targetsToRemove.append(target);
                removedEvent.pushTarget(*target->node, core::TimeKeyType_FFD, mTransformFrame);
            }
        }

        if (!acceptedTargets.isEmpty()) {
            cmnd::ScopedMacro macro(mProject.commandStack(), CmndName::tr("Free transform FFD"));
            auto notifier = new TimeLineUtil::Notifier(mProject);
            macro.grabListener(notifier);
            notifier->event().setType(core::TimeLineEvent::Type_ChangeKeyValue);
            for (int i = 0; i < acceptedTargets.size(); ++i) {
                Target* target = acceptedTargets[i];
                notifier->event().pushTarget(*target->node, core::TimeKeyType_FFD, mTransformFrame);
                mProject.commandStack().push(new cmnd::AssignMemory(
                    target->keyOwner.key->data().positions(),
                    acceptedPositions[i].constData(),
                    sizeof(gl::Vector3) * acceptedPositions[i].size()
                ));
            }
        }

        if (changedEvent.hasAnyTargets()) {
            mProject.onTimeLineModified(changedEvent, false);
        }
        if (!targetsToRemove.isEmpty()) {
            cmnd::ScopedMacro macro(
                mProject.commandStack(), aAccepted ? CmndName::tr("Remove unchanged FFD transform keys")
                                                   : CmndName::tr("Cancel FFD transform")
            );
            auto notifier = new TimeLineUtil::Notifier(mProject);
            macro.grabListener(notifier);
            notifier->event() = removedEvent;
            for (Target* target : targetsToRemove) {
                mProject.commandStack().push(target->node->timeLine()->createRemover(
                    core::TimeKeyType_FFD, mTransformFrame
                ));
            }
        }
        mSuppressEvents = false;

        mTransformActive = false;
        mTransformDrag = TransformDrag_None;
        mTransformTargets.clear();
        mFramePoints.clear();
        if (mOnTransformStateChanged) {
            mOnTransformStateChanged(false);
        }
    }

    void MaskMode::renderQt(const core::RenderInfo& aInfo, QPainter& aPainter) {
        if (mTransformActive) {
            QPolygonF frame;
            static const int kFrameSegments = 8;
            for (int side = 0; side < 4; ++side) {
                for (int segment = 0; segment < kFrameSegments; ++segment) {
                    const float ratio = static_cast<float>(segment) / kFrameSegments;
                    QVector2D worldPoint;
                    if (side == 0) {
                        worldPoint = QVector2D(
                            mFrameMin.x() + (mFrameMax.x() - mFrameMin.x()) * ratio, mFrameMin.y()
                        );
                    } else if (side == 1) {
                        worldPoint = QVector2D(
                            mFrameMax.x(), mFrameMin.y() + (mFrameMax.y() - mFrameMin.y()) * ratio
                        );
                    } else if (side == 2) {
                        worldPoint = QVector2D(
                            mFrameMax.x() - (mFrameMax.x() - mFrameMin.x()) * ratio, mFrameMax.y()
                        );
                    } else {
                        worldPoint = QVector2D(
                            mFrameMin.x(), mFrameMax.y() - (mFrameMax.y() - mFrameMin.y()) * ratio
                        );
                    }
                    frame.append(aInfo.camera.toScreenPos(mapTransformPoint(worldPoint)).toPointF());
                }
            }
            aPainter.save();
            aPainter.setRenderHint(QPainter::Antialiasing, true);
            aPainter.setPen(QPen(QColor(30, 110, 255), 2.0));
            aPainter.setBrush(Qt::NoBrush);
            aPainter.drawPolygon(frame);
            aPainter.setPen(QPen(QColor(255, 0, 220), 1.5));
            aPainter.setBrush(QColor(255, 0, 220));
            for (const QVector2D& point : mFramePoints) {
                aPainter.drawEllipse(aInfo.camera.toScreenPos(point).toPointF(), 5.0, 5.0);
            }
            const QPointF pivot = aInfo.camera.toScreenPos(mPivot).toPointF();
            aPainter.setBrush(Qt::NoBrush);
            aPainter.drawEllipse(pivot, 6.0, 6.0);
            aPainter.drawLine(pivot + QPointF(-9.0, 0.0), pivot + QPointF(9.0, 0.0));
            aPainter.drawLine(pivot + QPointF(0.0, -9.0), pivot + QPointF(0.0, 9.0));
            aPainter.restore();
            return;
        }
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
