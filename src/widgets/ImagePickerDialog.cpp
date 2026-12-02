#include "ImagePickerDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSize>
#include <QVBoxLayout>

namespace {

constexpr int kIconDiameter = 96;

// Restricted to what QImageReader can actually decode-and-thumbnail; this is
// an *images* folder, so anything else dropped in there by hand (via the OS
// file manager, outside this dialog) is simply not shown here.
QStringList imageNameFilters()
{
    return { QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
             QStringLiteral("*.gif"), QStringLiteral("*.bmp"), QStringLiteral("*.webp"),
             QStringLiteral("*.svg") };
}

constexpr int kIsDirRole = Qt::UserRole + 1;

}

ImagePickerDialog::ImagePickerDialog(QString imagesRootDir, QWidget *parent)
    : QDialog(parent)
    , m_rootDir(std::move(imagesRootDir))
{
    QDir().mkpath(m_rootDir);

    setWindowTitle(tr("Choose an Image"));
    resize(560, 480);

    m_upButton = new QPushButton;
    m_upButton->setIcon(QIcon(QStringLiteral(":/icons/go_back_folder.svg")));
    m_upButton->setToolTip(tr("Back"));

    m_pathLabel = new QLabel;

    auto *newFolderButton = new QPushButton(tr("New Folder"));
    newFolderButton->setIcon(QIcon(QStringLiteral(":/icons/new-folder.svg")));

    auto *addImageButton = new QPushButton(tr("Add Image"));
    addImageButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addWidget(m_upButton);
    toolbarLayout->addWidget(m_pathLabel, 1);
    toolbarLayout->addWidget(newFolderButton);
    toolbarLayout->addWidget(addImageButton);

    m_list = new QListWidget;
    m_list->setViewMode(QListWidget::IconMode);
    m_list->setIconSize(QSize(kIconDiameter, kIconDiameter));
    m_list->setResizeMode(QListWidget::Adjust);
    m_list->setWrapping(true);
    m_list->setMovement(QListWidget::Static);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setSpacing(8);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_chooseButton = buttonBox->button(QDialogButtonBox::Ok);
    m_chooseButton->setText(tr("Choose"));
    m_chooseButton->setEnabled(false);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(toolbarLayout);
    mainLayout->addWidget(m_list, 1);
    mainLayout->addWidget(buttonBox);

    connect(m_upButton, &QPushButton::clicked, this, &ImagePickerDialog::onUpClicked);
    connect(newFolderButton, &QPushButton::clicked, this, &ImagePickerDialog::onNewFolderClicked);
    connect(addImageButton, &QPushButton::clicked, this, &ImagePickerDialog::onAddImageClicked);
    connect(m_list, &QListWidget::itemClicked, this, &ImagePickerDialog::onItemClicked);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &ImagePickerDialog::onItemDoubleClicked);
    connect(m_list, &QListWidget::currentItemChanged, this, &ImagePickerDialog::onCurrentItemChanged);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &ImagePickerDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &ImagePickerDialog::reject);

    refresh();
}

std::optional<QString> ImagePickerDialog::getImage(QWidget *parent, const QString &imagesRootDir,
                                                     const QString &currentRelativePath)
{
    ImagePickerDialog dialog(imagesRootDir, parent);

    if (!currentRelativePath.isEmpty()) {
        QStringList parts = currentRelativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!parts.isEmpty())
            parts.removeLast(); // just the containing folder, not the file itself
        if (QDir(imagesRootDir + QLatin1Char('/') + parts.join(QLatin1Char('/'))).exists()) {
            dialog.m_pathSegments = parts;
            dialog.refresh();
        }
    }

    if (dialog.exec() == QDialog::Accepted && !dialog.m_selectedRelativePath.isEmpty())
        return dialog.m_selectedRelativePath;
    return std::nullopt;
}

QString ImagePickerDialog::currentAbsoluteDir() const
{
    if (m_pathSegments.isEmpty())
        return m_rootDir;
    return m_rootDir + QLatin1Char('/') + m_pathSegments.join(QLatin1Char('/'));
}

QString ImagePickerDialog::relativePathFor(const QString &entryName) const
{
    QStringList parts = m_pathSegments;
    parts.append(entryName);
    return parts.join(QLatin1Char('/'));
}

void ImagePickerDialog::refresh()
{
    m_list->clear();
    m_chooseButton->setEnabled(false);
    m_selectedRelativePath.clear();

    m_upButton->setEnabled(!m_pathSegments.isEmpty());
    m_pathLabel->setText(m_pathSegments.isEmpty() ? tr("Root") : m_pathSegments.join(QStringLiteral(" / ")));

    const QDir dir(currentAbsoluteDir());

    const QIcon folderIcon(QStringLiteral(":/icons/folder-closed.svg"));
    for (const QFileInfo &info : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        auto *item = new QListWidgetItem(folderIcon, info.fileName());
        item->setData(Qt::UserRole, info.fileName());
        item->setData(kIsDirRole, true);
        m_list->addItem(item);
    }

    for (const QFileInfo &info : dir.entryInfoList(imageNameFilters(), QDir::Files, QDir::Name)) {
        const QPixmap pixmap(info.absoluteFilePath());
        const QIcon icon = pixmap.isNull()
            ? QIcon(QStringLiteral(":/icons/new-file.svg"))
            : QIcon(pixmap.scaled(QSize(kIconDiameter, kIconDiameter), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        auto *item = new QListWidgetItem(icon, info.fileName());
        item->setData(Qt::UserRole, info.fileName());
        item->setData(kIsDirRole, false);
        m_list->addItem(item);
    }
}

void ImagePickerDialog::navigateInto(const QString &folderName)
{
    m_pathSegments.append(folderName);
    refresh();
}

void ImagePickerDialog::onUpClicked()
{
    if (m_pathSegments.isEmpty())
        return;
    m_pathSegments.removeLast();
    refresh();
}

void ImagePickerDialog::onItemClicked(QListWidgetItem *item)
{
    if (item->data(kIsDirRole).toBool())
        navigateInto(item->data(Qt::UserRole).toString());
}

void ImagePickerDialog::onItemDoubleClicked(QListWidgetItem *item)
{
    if (item->data(kIsDirRole).toBool()) {
        navigateInto(item->data(Qt::UserRole).toString());
    } else {
        m_selectedRelativePath = relativePathFor(item->data(Qt::UserRole).toString());
        accept();
    }
}

void ImagePickerDialog::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    m_chooseButton->setEnabled(current && !current->data(kIsDirRole).toBool());
    m_selectedRelativePath = current && !current->data(kIsDirRole).toBool()
        ? relativePathFor(current->data(Qt::UserRole).toString())
        : QString();
}

void ImagePickerDialog::onNewFolderClicked()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New Folder"), tr("Folder name:"),
                                                 QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;

    if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
        QMessageBox::warning(this, tr("New Folder"), tr("Folder names can't contain a path separator."));
        return;
    }

    QDir dir(currentAbsoluteDir());
    if (dir.exists(name)) {
        QMessageBox::warning(this, tr("New Folder"), tr("A folder named \"%1\" already exists here.").arg(name));
        return;
    }

    if (!dir.mkdir(name)) {
        QMessageBox::warning(this, tr("New Folder"), tr("Could not create the folder."));
        return;
    }

    refresh();
}

void ImagePickerDialog::onAddImageClicked()
{
    const QString sourcePath = QFileDialog::getOpenFileName(
        this, tr("Add Image"), QString(),
        tr("Images (%1)").arg(imageNameFilters().join(QLatin1Char(' '))));
    if (sourcePath.isEmpty())
        return;

    const QString fileName = QFileInfo(sourcePath).fileName();
    const QString destPath = currentAbsoluteDir() + QLatin1Char('/') + fileName;

    if (QFile::exists(destPath)) {
        QMessageBox::warning(this, tr("Add Image"),
            tr("A file named \"%1\" already exists here. Rename the source file and try again.").arg(fileName));
        return;
    }

    if (!QFile::copy(sourcePath, destPath)) {
        QMessageBox::warning(this, tr("Add Image"), tr("Could not copy the image into the book."));
        return;
    }

    refresh();
}
