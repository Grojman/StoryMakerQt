#pragma once

#include <QDialog>
#include <QStringList>

#include <optional>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;

// Modal browser over a book's shared images folder (see
// BookFileService::kImagesDirName) -- folders and images as a wrapping icon
// grid, with up/breadcrumb navigation, "New Folder", and "Add Image" (copies
// a file chosen from outside the book in). Not specific to Character: any
// element that stores a path into the shared pool (Chapter::imagePath(),
// CoverPage::imagePath(), Character::imagePath(), ...) can reuse this
// through the static getImage() entry point rather than rolling its own.
class ImagePickerDialog : public QDialog
{
    Q_OBJECT

public:
    // imagesRootDir: absolute path to the book's images folder (already
    // created by BookFileService::createBook()/openBook()). currentRelativePath,
    // if given, is used only to open the browser at the folder that already
    // contains it -- it is not pre-selected. Returns the chosen image's path
    // relative to imagesRootDir (forward-slash separated, the same
    // convention documented on Character::imagePath() and friends), or
    // nullopt if the user cancelled.
    static std::optional<QString> getImage(QWidget *parent, const QString &imagesRootDir,
                                            const QString &currentRelativePath = {});

private slots:
    void onItemClicked(QListWidgetItem *item);
    void onItemDoubleClicked(QListWidgetItem *item);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onUpClicked();
    void onNewFolderClicked();
    void onAddImageClicked();

private:
    explicit ImagePickerDialog(QString imagesRootDir, QWidget *parent = nullptr);

    // Rebuilds the grid from the current directory (m_rootDir + m_pathSegments)
    // and refreshes the breadcrumb label / Up button's enabled state.
    void refresh();
    void navigateInto(const QString &folderName);
    QString currentAbsoluteDir() const;
    // folderName/fileName relative to currentAbsoluteDir(); returns the full
    // path relative to m_rootDir, forward-slash separated regardless of platform.
    QString relativePathFor(const QString &entryName) const;

    QString m_rootDir;
    QStringList m_pathSegments;
    QString m_selectedRelativePath;

    QListWidget *m_list = nullptr;
    QPushButton *m_upButton = nullptr;
    QLabel *m_pathLabel = nullptr;
    QPushButton *m_chooseButton = nullptr;
};
