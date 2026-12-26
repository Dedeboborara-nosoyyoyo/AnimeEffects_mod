#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QMenuBar>
#include <QFileDialog>
#include <QImage>
#include <QMessageBox>
#include <QPainter>
#include <QSplitter>
#include "img/PSDReader.h"
#include "img/PSDUtil.h"
#include "img/Util.h"
#include "gui/ResourceDialog.h"
#include "gui/MainMenuBar.h"
#include "gui/res/res_ResourceUpdater.h"

namespace gui {

class ResourcePreviewWidget: public QWidget {
public:
    explicit ResourcePreviewWidget(QWidget* aParent):
        QWidget(aParent),
        mImage(),
        mName() {
        setMinimumHeight(100);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setPreview(const QImage& aImage, const QString& aName) {
        mImage = aImage;
        mName = aName;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        constexpr int tileSize = 12;
        const QColor lightGray(205, 205, 205);
        const QColor darkGray(150, 150, 150);
        for (int y = 0; y < height(); y += tileSize) {
            for (int x = 0; x < width(); x += tileSize) {
                painter.fillRect(
                    QRect(x, y, tileSize, tileSize),
                    ((x / tileSize + y / tileSize) % 2 == 0) ? lightGray : darkGray
                );
            }
        }

        const QRect imageArea = rect().adjusted(8, mName.isEmpty() ? 8 : 28, -8, -8);
        if (!mImage.isNull()) {
            const QImage scaled = mImage.scaled(imageArea.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            painter.drawImage(
                QPoint(imageArea.center().x() - scaled.width() / 2, imageArea.center().y() - scaled.height() / 2),
                scaled
            );
        } else if (mName.isEmpty()) {
            painter.setPen(QColor(55, 55, 55));
            painter.drawText(rect(), Qt::AlignCenter, tr("Select an image to preview"));
        }

        if (!mName.isEmpty()) {
            painter.fillRect(QRect(0, 0, width(), 22), QColor(35, 35, 35, 190));
            painter.setPen(Qt::white);
            painter.drawText(QRect(8, 0, width() - 16, 22), Qt::AlignVCenter | Qt::AlignLeft, mName);
        }
    }

private:
    QImage mImage;
    QString mName;
};

ResourceDialog::ResourceDialog(ViaPoint& aViaPoint, bool aModal, QWidget* aParent):
    EasyDialog(tr("Resource Window"), aParent, aModal),
    mViaPoint(aViaPoint),
    mProject(),
    mTree(),
    mPreview() {
    // menu bar
    if (!aModal) {
        // Remove redundant menu
        auto menuBar = new QMenuBar(this);
        // auto fileMenu = new QMenu(tr("File"), menuBar);
        auto addResource = new QAction(tr("Add Resources"));
        connect(addResource, &QAction::triggered, this, &ResourceDialog::onAddResourceTriggered);
        // fileMenu->addAction(addResource);
        menuBar->setNativeMenuBar(false);
        menuBar->addAction(addResource);
        // menuBar->addMenu(fileMenu);
        menuBar->show();
        this->setMenuBar(menuBar);

        connect(this, &QDialog::finished, [&](int) {
            if (aViaPoint.mainMenuBar()) {
                aViaPoint.mainMenuBar()->setShowResourceWindow(false);
            }
        });
    }

    // resource tree
    mTree = new ResourceTreeWidget(aViaPoint, !aModal, this);
    mTree->setSelectionMode(QAbstractItemView::ExtendedSelection);

    auto splitter = new QSplitter(Qt::Vertical, this);
    mPreview = new ResourcePreviewWidget(splitter);
    mTree->setMinimumHeight(120);
    splitter->addWidget(mPreview);
    splitter->addWidget(mTree);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(6);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({160, 420});
    this->setMainWidget(splitter, false);

    mTree->onNodeSelectionChanged.connect(this, &ResourceDialog::updatePreview);
    connect(mTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem*, QTreeWidgetItem*) {
        updatePreview(NodeList());
    });

    // modal only
    if (aModal) {
        // button box
        this->setOkCancel();
        this->setOkEnable(false);

        // updater
        mTree->onNodeSelectionChanged.connect([=](const NodeList& aNodes) {
            this->mNodeList.clear();
            for (auto node : aNodes) {
                if (node->data().hasImage()) {
                    this->mNodeList.push_back(node);
                }
            }
            const bool isValid = !this->mNodeList.isEmpty();
            this->setOkEnable(isValid);
        });
    }
}

void ResourceDialog::setProject(core::Project* aProject) {
    if (aProject) {
        mProject = aProject->pointee();
    } else {
        mProject.reset();
    }
    mTree->setProject(aProject);
}

void ResourceDialog::updateResourcePath() {
    if (mProject) {
        mTree->updateTreeRootName(mProject->resourceHolder());
    }
}

void ResourceDialog::refreshResources() { mTree->refreshResources(); }

bool ResourceDialog::hasValidNode() const { return this->result() == QDialog::Accepted && !mNodeList.isEmpty(); }

void ResourceDialog::onAddResourceTriggered(bool) {
    if (!mProject)
        return;

    const QStringList fileName = QFileDialog::getOpenFileNames(
        this, tr("Open Files"), "", "ImageFile (*.psd *.jpg *.jpeg *.png *.gif *.tiff *.tif *.webp)"
    );
    if (fileName.isEmpty())
        return;

    for (int i = 0; i < fileName.count(); i++) {
        mTree->load(fileName[i]);
    }
}

void ResourceDialog::updatePreview(const NodeList&) {
    img::ResourceNode* node = mTree->currentSelectedImageNode();
    if (!node || !node->data().hasImage()) {
        mPreview->setPreview(QImage(), QString());
        return;
    }

    const img::Buffer& buffer = node->data().image();
    QImage::Format format = QImage::Format_Invalid;
    int bytesPerPixel = 0;
    switch (buffer.format()) {
    case img::Format_RGBA8:
        format = QImage::Format_RGBA8888;
        bytesPerPixel = 4;
        break;
    case img::Format_RGB8:
        format = QImage::Format_RGB888;
        bytesPerPixel = 3;
        break;
    case img::Format_A8:
        format = QImage::Format_Alpha8;
        bytesPerPixel = 1;
        break;
    default:
        mPreview->setPreview(QImage(), node->data().identifier());
        return;
    }

    const QSize size = buffer.pixelSize();
    const QImage image(
        buffer.data(), size.width(), size.height(), size.width() * bytesPerPixel, format
    );
    mPreview->setPreview(image.copy().convertToFormat(QImage::Format_ARGB32), node->data().identifier());
}

void ResourceDialog::keyPressEvent(QKeyEvent* aEvent) {
    EasyDialog::keyPressEvent(aEvent);

    if (!this->isModal()) {
        mViaPoint.throwKeyPressingToKeyCommandInvoker(aEvent);
    }
}

void ResourceDialog::keyReleaseEvent(QKeyEvent* aEvent) {
    EasyDialog::keyReleaseEvent(aEvent);

    if (!this->isModal()) {
        mViaPoint.throwKeyReleasingToKeyCommandInvoker(aEvent);
    }
}

} // namespace gui
