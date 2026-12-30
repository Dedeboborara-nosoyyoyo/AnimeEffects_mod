#ifndef GUI_ONIONSKINSETUPDIALOG_H
#define GUI_ONIONSKINSETUPDIALOG_H

#include <functional>
#include <QDockWidget>
#include "gui/MainViewSetting.h"

class QComboBox;
class QPushButton;
class QSpinBox;

namespace gui {

class OnionSkinSetupDialog: public QDockWidget {
public:
    OnionSkinSetupDialog(OnionSkinSettings& aSettings, const std::function<void()>& aOnChanged, QWidget* aParent);
    void setMode(OnionSkinMode aMode);

private:
    void chooseTint(bool aPrevious);
    void updateTintButton(QPushButton* aButton, const QColor& aColor);

    OnionSkinSettings& mSettings;
    std::function<void()> mOnChanged;
    QPushButton* mPreviousTintButton;
    QPushButton* mNextTintButton;
    QSpinBox* mOpacityBox;
    QComboBox* mBlendModeBox;
    QComboBox* mModeBox;
    QComboBox* mScopeBox;
    QComboBox* mOrderBox;
};

} // namespace gui

#endif // GUI_ONIONSKINSETUPDIALOG_H
