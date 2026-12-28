#include "gl/Global.h"
#include "core/MeshTransformerResource.h"
#include "ctrl/FFDEditor.h"
#include "ctrl/ffd/ffd_BrushMode.h"
#include "ctrl/ffd/ffd_DragMode.h"
#include "gl/Util.h"
#include "gl/ComputeTexture1D.h"
#include <QPushButton>
#include <QMessageBox>

using namespace core;

namespace ctrl {

//-------------------------------------------------------------------------------------------------
FFDEditor::FFDEditor(Project& aProject, DriverResources& aDriverResources, UILogger& aUILogger):
    mProject(aProject),
    mDriverResources(aDriverResources),
    mUILogger(aUILogger),
    mParam(),
    mCurrent(),
    mMaskMode(nullptr),
    mMaskPolygon(),
    mRootTarget(),
    mTargets() {
    // setup shader
    if (!mDriverResources.meshTransformerResource()) {
        gl::Global::makeCurrent();
        mDriverResources.grabMeshTransformerResoure(new core::MeshTransformerResource());
        mDriverResources.meshTransformerResource()->setup("./data/shader/MeshTransformVert.glsl");
    }
    if (!mDriverResources.ffdTaskResource()) {
        gl::Global::makeCurrent();
        mDriverResources.grabFFDTaskResource(new ffd::TaskResource());
        mDriverResources.ffdTaskResource()->setup(
            "./data/shader/FreeFormDeformVert.glsl",
            "./data/shader/FFDEraseVert.glsl",
            "./data/shader/FFDFocusVertexVert.glsl",
            "./data/shader/FFDBlurVert.glsl",
            "./data/shader/FFDSoftDragVert.glsl"
        );
    }

#if 0
    gl::Global::Functions& ggl = gl::Global::functions();
    gl::EasyShaderProgram program;
    {
        gl::ExtendShader source;

        // parse shader source
        if (!source.openFromFileVert("./data/shader/TestBlurVert.glsl"))
        {
            XC_FATAL_ERROR("OpenGL Error", "Failed to open vertex shader.", source.log());
        }
        if (!source.openFromFileFrag("./data/shader/TestBlurVert.glsl"))
        {
            XC_FATAL_ERROR("OpenGL Error", "Failed to open fragment shader.", source.log());
        }

        // resolve variation
        if (!source.resolveVariationSeparate())
        {
            XC_FATAL_ERROR("OpenGL Error", "Failed to resolve shader variation.",
                           source.log());
        }

        // set shader source
        program.setVertexSource(source);

        // feedback
        static const GLchar* kVaryings[] = {
            "outPosition"
        };
        ggl.glTransformFeedbackVaryings(
                    program.id(), 1, kVaryings, GL_SEPARATE_ATTRIBS);

        // link shader
        if (!program.link())
        {
            XC_FATAL_ERROR("OpenGL Error", "Failed to link shader.", program.log());
        }
        XC_ASSERT(ggl.glGetError() == GL_NO_ERROR);
    }

    static const int inCount = 8;

    gl::BufferObject outPosition(GL_TRANSFORM_FEEDBACK_BUFFER);
    outPosition.resetData<gl::Vector3>(inCount, GL_STREAM_READ);

    gl::ComputeTexture1D texture(gl::ComputeTexture1D::CompoType_F32, 3);
    static const gl::Vector3 texPosition[] = {
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 2.0f, 0.0f },
        { 0.0f, 3.0f, 0.0f },
        { 0.0f, 4.0f, 0.0f },
        { 0.0f, 5.0f, 0.0f },
        { 0.0f, 6.0f, 0.0f },
        { 0.0f, 7.0f, 0.0f }
    };
    static const gl::Vector3 texPosition2[] = {
        { 0.0f, 0.0f, 0.0f },
        { 1.0f, 0.0f, 1.0f },
        { 2.0f, 0.0f, 2.0f },
        { 3.0f, 0.0f, 3.0f },
        { 4.0f, 0.0f, 4.0f },
        { 5.0f, 0.0f, 5.0f },
        { 6.0f, 0.0f, 6.0f },
        { 7.0f, 0.0f, 7.0f }
    };
    //texture.create(texPosition, inCount);
    texture.create(texPosition, inCount);
    texture.update(texPosition2);

    gl::Util::resetRenderState();
    ggl.glEnable(GL_RASTERIZER_DISCARD);
    //ggl.glEnable(GL_TEXTURE_1D);
    ggl.glActiveTexture(GL_TEXTURE0);
    ggl.glBindTexture(GL_TEXTURE_1D, texture.id());
    {
        static const gl::Vector3 inPosition[] = {
            { 0.0f, 0.0f, 7.0f },
            { 1.0f, 0.0f, 6.0f },
            { 2.0f, 0.0f, 5.0f },
            { 3.0f, 0.0f, 4.0f },
            { 4.0f, 0.0f, 3.0f },
            { 5.0f, 0.0f, 2.0f },
            { 6.0f, 0.0f, 1.0f },
            { 7.0f, 0.0f, 0.0f }
        };

        static const float inIndex[] = {
            0, 1, 2, 3, 4, 5, 6, 7
        };

        program.bind();

        program.setAttributeArray("inPosition", inPosition);
        program.setAttributeArray("inIndex", inIndex);
        program.setUniformValue("uTexture", 0);
        program.setUniformValue("uCount", inCount);

        ggl.glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, outPosition.id());

        ggl.glBeginTransformFeedback(GL_POINTS);
        ggl.glDrawArrays(GL_POINTS, 0, inCount);
        ggl.glEndTransformFeedback();

        program.release();
    }
    ggl.glDisable(GL_RASTERIZER_DISCARD);
    ggl.glActiveTexture(GL_TEXTURE0);
    ggl.glBindTexture(GL_TEXTURE_1D, 0);
    //ggl.glDisable(GL_TEXTURE_1D);

    XC_ASSERT(ggl.glGetError() == GL_NO_ERROR);

    QScopedArrayPointer<gl::Vector3> destPosition;
    destPosition.reset(new gl::Vector3[inCount]);

    outPosition.bind();
    ggl.glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, sizeof(gl::Vector3) * inCount, destPosition.data());
    outPosition.release();

    for (int i = 0; i < inCount; ++i)
    {
        qDebug() << "result" << destPosition[i].pos();
    }

    XC_ASSERT(ggl.glGetError() == GL_NO_ERROR);
#endif
}

FFDEditor::~FFDEditor() { finalize(); }

void FFDEditor::finalize() {
    mMaskMode = nullptr;
    mCurrent.reset();
    qDeleteAll(mTargets);
    mTargets.clear();
    mMaskPolygon.clear();
    mRootTarget = nullptr;
}

bool FFDEditor::setTarget(ObjectNode* aTarget) {
    if (aTarget != mRootTarget) {
        resolvePendingTransform(UILog::tr("layer"));
    }
    finalize();

    mRootTarget = aTarget;
    if (mRootTarget) {
        QString message;
        if (!resetCurrentTarget(&message)) {
            mRootTarget = nullptr;
            if (!message.isEmpty()) {
                mUILogger.pushLog(UILog::tr("FFD Editor : ") + message, UILogType_Warn);
            }
        }
    }
    return mRootTarget;
}

void FFDEditor::updateParam(const FFDParam& aParam) {
    auto prevType = mParam.type;
    const bool clearRequested = mParam.maskClearRequest != aParam.maskClearRequest;
    const bool startTransform = mParam.freeTransformStartRequest != aParam.freeTransformStartRequest;
    const bool acceptTransform = mParam.freeTransformAcceptRequest != aParam.freeTransformAcceptRequest;
    const bool cancelTransform = mParam.freeTransformCancelRequest != aParam.freeTransformCancelRequest;
    if (prevType != aParam.type) {
        resolvePendingTransform(UILog::tr("tool"));
    }
    mParam = aParam;

    if (clearRequested) {
        clearMask();
    }
    if (prevType != mParam.type) {
        resetCurrentTarget();
    }
    if (mCurrent) {
        mCurrent->updateParam(aParam);
    }
    if (mMaskMode) {
        if (startTransform && !mMaskMode->beginFreeTransform(mProject.animator().currentFrame().get())) {
            onTransformStateChanged(false);
            mUILogger.pushLog(UILog::tr("Free Transform : No free vertices to transform."), UILogType_Warn);
        } else if (acceptTransform) {
            mMaskMode->acceptFreeTransform();
            resetCurrentTarget();
        } else if (cancelTransform) {
            mMaskMode->cancelFreeTransform();
            resetCurrentTarget();
        }
    }
}

void FFDEditor::prepareForContextChange(const QString& aReason) { resolvePendingTransform(aReason); }

bool FFDEditor::canAdjustBrushRadius() const {
    return mParam.type != FFDParam::Type_Select && mCurrent && (
        mParam.type == FFDParam::Type_Pencil || mParam.type == FFDParam::Type_Eraser ||
        (mParam.type == FFDParam::Type_Drag && mParam.softSelection)
    );
}

void FFDEditor::setBrushRadiusAdjustmentActive(bool aIsActive) {
    if (mCurrent && canAdjustBrushRadius()) {
        mCurrent->setRadiusAdjustmentActive(aIsActive);
    }
}

bool FFDEditor::updateCursor(const CameraInfo& aCamera, const AbstractCursor& aCursor) {
    if (!mRootTarget)
        return false;

    if (mCurrent) {
        return mCurrent->updateCursor(aCamera, aCursor);
    }
    return false;
}

void FFDEditor::updateEvent(EventType aType) {
    if (mMaskMode && mMaskMode->suppressingEvents()) {
        return;
    }
    QString reason;
    switch (aType) {
    case EventType_Frame:
        reason = UILog::tr("frame");
        break;
    case EventType_TimeKey:
        reason = UILog::tr("key");
        break;
    case EventType_Tree:
        reason = UILog::tr("layer or object");
        break;
    case EventType_Resource:
        reason = UILog::tr("resource");
        break;
    case EventType_ProjectAttribute:
        reason = UILog::tr("project settings");
        break;
    }
    resolvePendingTransform(reason);
    clearMask();
    resetCurrentTarget();
}

void FFDEditor::resolvePendingTransform(const QString& aReason) {
    if (!mMaskMode || !mMaskMode->freeTransformActive()) {
        return;
    }

    QMessageBox dialog(
        QMessageBox::Question,
        UILog::tr("Free Transform"),
        UILog::tr("A free transform is active. Apply it before changing %1?").arg(aReason),
        QMessageBox::NoButton
    );
    QPushButton* applyButton = dialog.addButton(UILog::tr("Apply"), QMessageBox::AcceptRole);
    dialog.addButton(UILog::tr("Discard"), QMessageBox::DestructiveRole);
    dialog.setDefaultButton(applyButton);
    dialog.exec();

    if (dialog.clickedButton() == applyButton) {
        mMaskMode->acceptFreeTransform();
    } else {
        mMaskMode->cancelFreeTransform();
    }
}

core::LayerMesh* FFDEditor::getCurrentAreaMesh(core::ObjectNode& aNode) const {
    if (!aNode.timeLine())
        return nullptr;
    return aNode.timeLine()->current().ffdMesh();
}

bool FFDEditor::resetCurrentTarget(QString* aMessage) {
    mMaskMode = nullptr;
    mCurrent.reset();
    QVector<ffd::Target*> prevTargets = mTargets;
    mTargets.clear();

    gl::Global::makeCurrent();

    // reset targets
    for (ObjectNode::Iterator itr(mRootTarget); itr.hasNext();) {
        ObjectNode* node = itr.next();
        XC_PTR_ASSERT(node);
        LayerMesh* areaMesh = getCurrentAreaMesh(*node);

        if (node->timeLine() && areaMesh && areaMesh->vertexCount() > 0) {
            bool found = false;
            for (auto prev : prevTargets) {
                if (prev->node == node) {
                    prevTargets.removeOne(prev);
                    mTargets.push_back(prev);
                    found = true;
                    break;
                }
            }
            if (!found) {
                // push target
                mTargets.push_back(new ffd::Target(node));
                // create task
                mTargets.back()->task.reset(
                    new ffd::Task(*mDriverResources.ffdTaskResource(), *mDriverResources.meshTransformerResource())
                );
            }
            mTargets.back()->task->resetDst(areaMesh->vertexCount());
            mTargets.back()->resetDeformationMask(areaMesh->vertexCount());
        }
    }

    updateTargetsKeys();
    qDeleteAll(prevTargets);

    if (mTargets.hasValidTarget()) {
        createMode();
    } else if (aMessage) {
        *aMessage = UILog::tr("There are no object with meshes.");
    }

    return !mTargets.isEmpty();
}

void FFDEditor::updateTargetsKeys() {
    // initialize each target
    for (int i = 0; i < mTargets.size(); ++i) {
        ObjectNode* node = mTargets[i]->node;
        TimeLine* line = node->timeLine();
        XC_PTR_ASSERT(line);

        const int frame = mProject.animator().currentFrame().get();

        const LayerMesh* mesh = line->current().ffdMesh();
        XC_ASSERT(mesh && mesh->vertexCount() > 0);
        TimeKey* areaKey = line->current().ffdMeshParent();

        // get key
        mTargets[i]->keyOwner.createKey(*line, *mesh, areaKey, frame);
    }
}

void FFDEditor::createMode() {
    mCurrent.reset();

    if (!mTargets.hasValidTarget())
        return;

    if (mParam.type == FFDParam::Type_Select) {
        mMaskMode = new ffd::MaskMode(
            mProject, mTargets, mParam, mMaskPolygon,
            [this](bool aIsActive) { onTransformStateChanged(aIsActive); }
        );
        mCurrent.reset(mMaskMode);
        mCurrent->updateParam(mParam);
        return;
    }

    switch (mParam.type) {
    case FFDParam::Type_Drag:
        mCurrent.reset(new ffd::DragMode(mProject, mTargets));
        break;
    case FFDParam::Type_Pencil:
    case FFDParam::Type_Eraser:
        mCurrent.reset(new ffd::BrushMode(mProject, mTargets));
        break;
    default:
        break;
    }

    if (mCurrent) {
        mCurrent->updateParam(mParam);
    }
}

void FFDEditor::renderQt(const RenderInfo& aInfo, QPainter& aPainter) {
    if (!mMaskPolygon.isEmpty()) {
        QPolygonF screenPolygon;
        for (const QPointF& point : mMaskPolygon) {
            screenPolygon.append(aInfo.camera.toScreenPos(point));
        }

        aPainter.save();
        aPainter.setRenderHint(QPainter::Antialiasing, true);
        aPainter.setPen(QPen(QColor(80, 210, 255), 1.5, Qt::DashLine));
        aPainter.setBrush(Qt::NoBrush);
        aPainter.drawPolygon(screenPolygon);
        aPainter.restore();
    }
    aPainter.save();
    aPainter.setPen(Qt::NoPen);
    aPainter.setBrush(QColor(255, 30, 30));
    for (const auto target : mTargets) {
        if (!target) {
            continue;
        }
        for (const QVector2D& position : target->blockedVertexPositions) {
            const QVector2D screenPos = aInfo.camera.toScreenPos(position);
            aPainter.drawEllipse(screenPos.toPointF(), 3.0, 3.0);
        }
    }
    aPainter.restore();
    if (mCurrent) {
        mCurrent->renderQt(aInfo, aPainter);
    }
}

void FFDEditor::clearMask() {
    for (auto target : mTargets) {
        if (target) {
            target->deformationMask.fill(1.0f);
            target->blockedVertexPositions.clear();
        }
    }
    mMaskPolygon.clear();
}

} // namespace ctrl
