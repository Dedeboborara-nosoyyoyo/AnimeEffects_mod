#include "gui/tool/tool_FFDPanel.h"
#include "gui/tool/tool_ItemTable.h"

namespace {
int kButtonSize = 23;
int kButtonSpace = kButtonSize;
} // namespace

namespace gui {
namespace tool {

    FFDPanel::FFDPanel(QWidget* aParent, GUIResources& aResources):
        QGroupBox(aParent),
        mResources(aResources),
        mParam(),
        mTypeGroup(),
        mMaskToolGroup(),
        mMaskOperationGroup(),
        mFreehandLasso(),
        mPolygonLasso(),
        mSubtractMask(),
        mAddMask(),
        mClearMaskButton(),
        mProtectOutsideSelection(),
        mFreeTransformButton(),
        mAcceptTransformButton(),
        mCancelTransformButton(),
        mTransformEditing(false),
        mHardnessGroup(),
        mRadiusAmountLabel(),
        mRadiusAmount(),
        mRadius(),
        mPressure(),
        mBlur(),
        mEraseHardnessGroup(),
        mEraseRadius(),
        mErasePressure(),
        mSoftSelection(),
        mHullVertices(),
        mSoftRadius(),
        mSoftHardness() {
        this->setTitle(tr("Free Form Deform"));
        createBrush();
        updateTypeParam(mParam.type);
    }

    void FFDPanel::createBrush() {
        if (mResources.getTheme().contains("high_dpi")) {
            kButtonSize = 36;
            kButtonSpace = kButtonSize;
        }
        // type
        mTypeGroup.reset(new SingleOutItem(4, QSize(kButtonSpace, kButtonSpace), this));
        mTypeGroup->setChoice(mParam.type);
        mTypeGroup->setGapAfter(2, 8);
        mTypeGroup->setText(ctrl::FFDParam::Type_Select, "S");
        mTypeGroup->setToolTips(
            QStringList() << tr("Move vertex") << tr("Deform mesh") << tr("Erase deformations")
                          << tr("Selection tools")
        );
        mTypeGroup->setIcons(
            QVector<QIcon>() << mResources.icon("move") << mResources.icon("pencil")
                             << mResources.icon("eraser") << QIcon()
        );
        mTypeGroup->connect([=](int aIndex) {
            this->mParam.type = (ctrl::FFDParam::Type)aIndex;
            this->updateTypeParam(this->mParam.type);
            this->onParamUpdated(true);
        });

        mMaskToolGroup.reset(new QButtonGroup(this));
        mMaskToolGroup->setExclusive(true);
        mMaskOperationGroup.reset(new QButtonGroup(this));
        mMaskOperationGroup->setExclusive(true);
        mFreehandLasso = new QPushButton(tr("Freehand"), this);
        mPolygonLasso = new QPushButton(tr("Polygon"), this);
        for (QPushButton* button : {mFreehandLasso, mPolygonLasso}) {
            button->setCheckable(true);
            button->setFocusPolicy(Qt::NoFocus);
            mMaskToolGroup->addButton(button);
        }
        mFreehandLasso->setToolTip(tr("Draw a freehand lasso to block vertices inside it."));
        mPolygonLasso->setToolTip(tr("Click to add polygon points; right-click to finish."));
        mFreehandLasso->connect(mFreehandLasso, &QPushButton::clicked, [=]() {
            this->mParam.type = ctrl::FFDParam::Type_Select;
            this->mParam.maskTool = ctrl::FFDParam::MaskTool_Freehand;
            this->mTypeGroup->setChoice(ctrl::FFDParam::Type_Select);
            this->updateTypeParam(this->mParam.type);
            this->onParamUpdated(true);
        });
        mPolygonLasso->connect(mPolygonLasso, &QPushButton::clicked, [=]() {
            this->mParam.type = ctrl::FFDParam::Type_Select;
            this->mParam.maskTool = ctrl::FFDParam::MaskTool_Polygon;
            this->mTypeGroup->setChoice(ctrl::FFDParam::Type_Select);
            this->updateTypeParam(this->mParam.type);
            this->onParamUpdated(true);
        });

        mSubtractMask = new QPushButton("-", this);
        mAddMask = new QPushButton("+", this);
        for (QPushButton* button : {mSubtractMask, mAddMask}) {
            button->setCheckable(true);
            button->setFocusPolicy(Qt::NoFocus);
            mMaskOperationGroup->addButton(button);
        }
        mAddMask->setChecked(true);
        mSubtractMask->setToolTip(tr("Subtract vertices inside the next lasso from the blocked mask."));
        mAddMask->setToolTip(tr("Add vertices inside the next lasso to the blocked mask."));
        mSubtractMask->connect(mSubtractMask, &QPushButton::clicked, [=]() {
            this->mParam.maskOperation = ctrl::FFDParam::MaskOperation_Subtract;
            this->onParamUpdated(false);
        });
        mAddMask->connect(mAddMask, &QPushButton::clicked, [=]() {
            this->mParam.maskOperation = ctrl::FFDParam::MaskOperation_Add;
            this->onParamUpdated(false);
        });

        mClearMaskButton = new QPushButton(tr("Clear mask"), this);
        mClearMaskButton->setFocusPolicy(Qt::NoFocus);
        mClearMaskButton->setToolTip(tr("Remove the temporary deformation mask."));
        mClearMaskButton->connect(mClearMaskButton, &QPushButton::clicked, [=]() {
            ++this->mParam.maskClearRequest;
            this->onParamUpdated(false);
        });

        mProtectOutsideSelection.reset(new CheckBoxItem(tr("Protect outside selection"), this));
        mProtectOutsideSelection->setToolTip(
            tr("Block vertices outside the lasso and leave the vertices inside it free to deform.")
        );
        mProtectOutsideSelection->setChecked(mParam.maskProtectOutside);
        mProtectOutsideSelection->connect([=](bool aChecked) {
            this->mParam.maskProtectOutside = aChecked;
            this->onParamUpdated(false);
        });

        mFreeTransformButton = new QPushButton(tr("Free Transform"), this);
        mFreeTransformButton->setFocusPolicy(Qt::NoFocus);
        mFreeTransformButton->setToolTip(
            tr("Transform free vertices with eight handles; drag the frame edge to rotate, or drag the center marker to move the pivot.")
        );
        mFreeTransformButton->connect(mFreeTransformButton, &QPushButton::clicked, [=]() {
            ++this->mParam.freeTransformStartRequest;
            this->onParamUpdated(true);
        });
        mAcceptTransformButton = new QPushButton(tr("Accept"), this);
        mCancelTransformButton = new QPushButton(tr("Cancel"), this);
        for (QPushButton* button : {mAcceptTransformButton, mCancelTransformButton}) {
            button->setFocusPolicy(Qt::NoFocus);
        }
        mAcceptTransformButton->connect(mAcceptTransformButton, &QPushButton::clicked, [=]() {
            ++this->mParam.freeTransformAcceptRequest;
            this->onParamUpdated(true);
        });
        mCancelTransformButton->connect(mCancelTransformButton, &QPushButton::clicked, [=]() {
            ++this->mParam.freeTransformCancelRequest;
            this->onParamUpdated(true);
        });
        updateMaskToolSelection();

        // hardness
        mHardnessGroup.reset(new SingleOutItem(3, QSize(kButtonSpace, kButtonSpace), this));
        mHardnessGroup->setChoice(mParam.hardness);
        mHardnessGroup->setToolTips(QStringList() << tr("Soft") << tr("Normal") << tr("Hard"));
        mHardnessGroup->setIcons(
            QVector<QIcon>() << mResources.icon("hardness1") << mResources.icon("hardness2")
                             << mResources.icon("hardness3")
        );
        mHardnessGroup->connect([=](int aIndex) {
            this->mParam.hardness = aIndex;
            this->onParamUpdated(false);
        });

        mRadiusAmountLabel = new QLabel(tr("Amount"), this);
        mRadiusAmount = new QSpinBox(this);
        mRadiusAmount->setRange(1, 100);
        mRadiusAmount->setValue(mParam.radiusAmount);
        mRadiusAmount->connect(mRadiusAmount, QOverload<int>::of(&QSpinBox::valueChanged), [=](int aValue) {
            this->mParam.radiusAmount = aValue;
            this->onParamUpdated(false);
        });

        static const int kScale = 100;

        // radius
        mRadius.reset(new SliderItem(tr("Radius"), this->palette(), this));
        mRadius->setAttribute(util::Range(5, 1000), mParam.radius, 50);
        mRadius->connectOnChanged([=](int aValue) {
            this->mParam.radius = aValue;
            this->onParamUpdated(false);
        });

        // pressure
        mPressure.reset(new SliderItem(tr("Pressure"), this->palette(), this));
        mPressure->setAttribute(util::Range(0, kScale), mParam.pressure * kScale, kScale / 10);
        mPressure->connectOnMoved([=](int aValue) {
            this->mParam.pressure = (float)aValue / kScale;
            this->onParamUpdated(false);
        });

        // blur
        mBlur.reset(new SliderItem(tr("Blur"), this->palette(), this));
        mBlur->setAttribute(util::Range(0, kScale), mParam.blur * kScale, kScale / 10);
        mBlur->connectOnMoved([=](int aValue) {
            this->mParam.blur = (float)aValue / kScale;
            this->onParamUpdated(false);
        });

        // erase hardness
        mEraseHardnessGroup.reset(new SingleOutItem(3, QSize(kButtonSpace, kButtonSpace), this));
        mEraseHardnessGroup->setChoice(mParam.eraseHardness);
        mEraseHardnessGroup->setToolTips(QStringList() << tr("Soft") << tr("Normal") << tr("Hard"));
        mEraseHardnessGroup->setIcons(
            QVector<QIcon>() << mResources.icon("hardness1") << mResources.icon("hardness2")
                             << mResources.icon("hardness3")
        );
        mEraseHardnessGroup->connect([=](int aIndex) {
            this->mParam.eraseHardness = aIndex;
            this->onParamUpdated(false);
        });

        // erase radius
        mEraseRadius.reset(new SliderItem(tr("Radius"), this->palette(), this));
        mEraseRadius->setAttribute(util::Range(5, 1000), mParam.eraseRadius, 50);
        mEraseRadius->connectOnChanged([=](int aValue) {
            this->mParam.eraseRadius = aValue;
            this->onParamUpdated(false);
        });

        // erase pressure
        mErasePressure.reset(new SliderItem(tr("Pressure"), this->palette(), this));
        mErasePressure->setAttribute(util::Range(0, kScale), mParam.erasePressure * kScale, kScale / 10);
        mErasePressure->connectOnMoved([=](int aValue) {
            this->mParam.erasePressure = (float)aValue / kScale;
            this->onParamUpdated(false);
        });

        mSoftSelection.reset(new CheckBoxItem(tr("Soft selection"), this));
        mSoftSelection->setChecked(mParam.softSelection);
        mSoftSelection->connect([=](bool aChecked) {
            this->mParam.softSelection = aChecked;
            this->updateTypeParam(this->mParam.type);
            this->onParamUpdated(false);
        });

        mSoftRadius.reset(new SliderItem(tr("Radius"), this->palette(), this));
        mSoftRadius->setAttribute(util::Range(5, 1000), mParam.softRadius, 50);
        mSoftRadius->enableVerticalDrag();
        mSoftRadius->connectOnChanged([=](int aValue) {
            this->mParam.softRadius = aValue;
            this->onParamUpdated(false);
        });

        mSoftHardness.reset(new SingleOutItem(3, QSize(kButtonSpace, kButtonSpace), this));
        mSoftHardness->setChoice(mParam.softHardness);
        mSoftHardness->setToolTips(QStringList() << tr("Soft") << tr("Normal") << tr("Hard"));
        mSoftHardness->setIcons(
            QVector<QIcon>() << mResources.icon("hardness1") << mResources.icon("hardness2")
                             << mResources.icon("hardness3")
        );
        mSoftHardness->connect([=](int aIndex) {
            this->mParam.softHardness = aIndex;
            this->onParamUpdated(false);
        });

        mHullVertices.reset(new CheckBoxItem(tr("Hull vertices"), this));
        mHullVertices->setToolTip(tr("Keep the soft-selection influence attached to the original vertex hull."));
        mHullVertices->setChecked(mParam.hullVertices);
        mHullVertices->connect([=](bool aChecked) {
            this->mParam.hullVertices = aChecked;
            this->onParamUpdated(false);
        });
    }

    void FFDPanel::updateMaskToolSelection() {
        mMaskToolGroup->setExclusive(false);
        mFreehandLasso->setChecked(mParam.maskTool == ctrl::FFDParam::MaskTool_Freehand);
        mPolygonLasso->setChecked(mParam.maskTool == ctrl::FFDParam::MaskTool_Polygon);
        mMaskToolGroup->setExclusive(true);
        mMaskOperationGroup->setExclusive(false);
        mSubtractMask->setChecked(mParam.maskOperation == ctrl::FFDParam::MaskOperation_Subtract);
        mAddMask->setChecked(mParam.maskOperation == ctrl::FFDParam::MaskOperation_Add);
        mMaskOperationGroup->setExclusive(true);
    }

    void FFDPanel::updateTypeParam(ctrl::FFDParam::Type aType) {
        const bool showMask = aType == ctrl::FFDParam::Type_Select;
        const bool showSelectionEdit = showMask && !mTransformEditing;
        mFreehandLasso->setVisible(showSelectionEdit);
        mPolygonLasso->setVisible(showSelectionEdit);
        mSubtractMask->setVisible(showSelectionEdit);
        mAddMask->setVisible(showSelectionEdit);
        mClearMaskButton->setVisible(showSelectionEdit);
        mProtectOutsideSelection->setVisible(showSelectionEdit);
        mFreeTransformButton->setVisible(showMask);
        mFreeTransformButton->setEnabled(!mTransformEditing);
        mAcceptTransformButton->setVisible(showMask && mTransformEditing);
        mCancelTransformButton->setVisible(showMask && mTransformEditing);

        const bool showPencil = (aType == ctrl::FFDParam::Type_Pencil);
        const bool showEraser = (aType == ctrl::FFDParam::Type_Eraser);

        mHardnessGroup->setVisible(showPencil);
        mRadiusAmountLabel->setVisible(showPencil || showEraser);
        mRadiusAmount->setVisible(showPencil || showEraser);
        mRadius->setVisible(showPencil);
        mPressure->setVisible(showPencil);
        mBlur->setVisible(showPencil);

        mEraseHardnessGroup->setVisible(showEraser);
        mEraseRadius->setVisible(showEraser);
        mErasePressure->setVisible(showEraser);

        const bool showSoftSelection = aType == ctrl::FFDParam::Type_Drag;
        mSoftSelection->setVisible(showSoftSelection);
        mSoftRadius->setVisible(showSoftSelection && mParam.softSelection);
        mSoftHardness->setVisible(showSoftSelection && mParam.softSelection);
        mHullVertices->setVisible(showSoftSelection && mParam.softSelection);
    }

    int FFDPanel::updateGeometry(const QPoint& aPos, int aWidth) {
        static const int kItemLeft = 8;
        static const int kItemTop = 26;

        const int itemWidth = aWidth - kItemLeft * 2;
        QPoint curPos(kItemLeft, kItemTop);

        // type
        curPos.setY(mTypeGroup->updateGeometry(curPos, itemWidth) + curPos.y() + 5);

        if (mParam.type == ctrl::FFDParam::Type_Select) {
            const int buttonGap = 5;
            const int maskButtonWidth = (itemWidth - buttonGap) / 2;
            if (!mTransformEditing) {
                mFreehandLasso->setGeometry(curPos.x(), curPos.y(), maskButtonWidth, 25);
                mPolygonLasso->setGeometry(
                    curPos.x() + maskButtonWidth + buttonGap, curPos.y(), maskButtonWidth, 25
                );
                curPos.setY(curPos.y() + 30);
                mSubtractMask->setGeometry(curPos.x(), curPos.y(), maskButtonWidth, 25);
                mAddMask->setGeometry(
                    curPos.x() + maskButtonWidth + buttonGap, curPos.y(), maskButtonWidth, 25
                );
                curPos.setY(curPos.y() + 30);
                mClearMaskButton->setGeometry(curPos.x(), curPos.y(), itemWidth, 25);
                curPos.setY(curPos.y() + 30);
                curPos.setY(mProtectOutsideSelection->updateGeometry(curPos, itemWidth) + curPos.y() + 3);
            }
            mFreeTransformButton->setGeometry(curPos.x(), curPos.y(), itemWidth, 25);
            curPos.setY(curPos.y() + 30);
            if (mTransformEditing) {
                mAcceptTransformButton->setGeometry(curPos.x(), curPos.y(), maskButtonWidth, 25);
                mCancelTransformButton->setGeometry(
                    curPos.x() + maskButtonWidth + buttonGap, curPos.y(), maskButtonWidth, 25
                );
                curPos.setY(curPos.y() + 30);
            }
        } else if (mParam.type == ctrl::FFDParam::Type_Drag) {
            curPos.setY(mSoftSelection->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            if (mParam.softSelection) {
                curPos.setY(mSoftRadius->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
                curPos.setY(mSoftHardness->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
                curPos.setY(mHullVertices->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            }
        } else if (mParam.type == ctrl::FFDParam::Type_Pencil) {
            // hardness
            curPos.setY(mHardnessGroup->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            mRadiusAmountLabel->setGeometry(curPos.x(), curPos.y(), itemWidth - 76, 24);
            mRadiusAmount->setGeometry(curPos.x() + itemWidth - 72, curPos.y(), 72, 24);
            curPos.setY(curPos.y() + 29);
            // radius
            curPos.setY(mRadius->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            // pressure
            curPos.setY(mPressure->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            // blur
            curPos.setY(mBlur->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
        } else if (mParam.type == ctrl::FFDParam::Type_Eraser) {
            // erase hardness
            curPos.setY(mEraseHardnessGroup->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            mRadiusAmountLabel->setGeometry(curPos.x(), curPos.y(), itemWidth - 76, 24);
            mRadiusAmount->setGeometry(curPos.x() + itemWidth - 72, curPos.y(), 72, 24);
            curPos.setY(curPos.y() + 29);
            // eraseRadius
            curPos.setY(mEraseRadius->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
            // erasePressure
            curPos.setY(mErasePressure->updateGeometry(curPos, itemWidth) + curPos.y() + 5);
        }

        this->setGeometry(aPos.x(), aPos.y(), aWidth, curPos.y());

        return aPos.y() + curPos.y();
    }

    void FFDPanel::setFreeTransformActive(bool aIsActive) {
        if (mTransformEditing == aIsActive) {
            return;
        }
        mTransformEditing = aIsActive;
        updateTypeParam(mParam.type);
        updateGeometry(pos(), width());
    }

    void FFDPanel::adjustBrushRadiusBySteps(int aSteps) {
        if (aSteps == 0)
            return;

        if (mParam.type == ctrl::FFDParam::Type_Pencil) {
            mRadius->setValue(mParam.radius + aSteps * mParam.radiusAmount);
        } else if (mParam.type == ctrl::FFDParam::Type_Eraser) {
            mEraseRadius->setValue(mParam.eraseRadius + aSteps * mParam.radiusAmount);
        } else if (mParam.type == ctrl::FFDParam::Type_Drag && mParam.softSelection) {
            mSoftRadius->setValue(mParam.softRadius + aSteps * mParam.radiusAmount);
        }
    }

} // namespace tool
} // namespace gui
