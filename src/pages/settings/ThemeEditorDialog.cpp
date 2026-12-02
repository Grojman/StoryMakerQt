#include "ThemeEditorDialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct PaletteRoleEntry
{
    const char *label;
    QPalette::ColorRole role;
};

// Same 14 roles Theme::fromJson()/toJson() read/write -- kept as a
// human-labeled local copy since Theme.cpp's own list is file-scoped there
// and has no labels (its JSON keys aren't meant for display).
//
// Each label is wrapped in QT_TRANSLATE_NOOP("ThemeEditorDialog", ...) rather
// than plain quotes: this table is static data, translated later at the
// point of use (paletteGrid->addWidget(new QLabel(tr(entries[i].label)),
// ...) below), not where it's declared. lupdate only ever extracts string
// *literals* passed directly to tr()/translate() -- tr(someVariable) is
// invisible to it, so without QT_TRANSLATE_NOOP these 14 strings would
// silently never make it into any .ts file (the code would still compile
// and call tr(), it would just never have a translation to find).
// QT_TRANSLATE_NOOP does nothing at runtime (it's just its second argument,
// unchanged) but still marks the string for extraction under the given
// context -- the plain, context-less QT_TR_NOOP() can't be used here since
// this table lives in an anonymous namespace, not inside the
// ThemeEditorDialog class tr() will actually be called on.
const QVector<PaletteRoleEntry> &paletteRoleEntries()
{
    static const QVector<PaletteRoleEntry> entries = {
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Window background"), QPalette::Window },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Window text"), QPalette::WindowText },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Base (input fields)"), QPalette::Base },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Alternate base (list rows)"), QPalette::AlternateBase },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Text"), QPalette::Text },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Placeholder text"), QPalette::PlaceholderText },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Button background"), QPalette::Button },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Button text"), QPalette::ButtonText },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Bright text"), QPalette::BrightText },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Highlight (selection)"), QPalette::Highlight },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Highlighted text"), QPalette::HighlightedText },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Link"), QPalette::Link },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Tooltip background"), QPalette::ToolTipBase },
        { QT_TRANSLATE_NOOP("ThemeEditorDialog", "Tooltip text"), QPalette::ToolTipText },
    };
    return entries;
}

}

ThemeEditorDialog::ThemeEditorDialog(QWidget *parent)
    : QDialog(parent)
{
    m_nameEdit = new QLineEdit;
    m_isDarkCheck = new QCheckBox(tr("Dark theme"));

    m_titleFontCombo = new QFontComboBox;
    m_bodyFontCombo = new QFontComboBox;

    auto *headerForm = new QFormLayout;
    headerForm->addRow(tr("Name:"), m_nameEdit);
    headerForm->addRow(QString(), m_isDarkCheck);
    headerForm->addRow(tr("Title font:"), m_titleFontCombo);
    headerForm->addRow(tr("Body font:"), m_bodyFontCombo);

    // --- Palette colors: every QPalette role Theme applies app-wide, laid
    // out as two side-by-side columns of label+swatch pairs (14 roles is
    // an awkward single column) -- column = (index / 7) * 3 leaves column
    // 2 as a spacer gap between the two label+swatch pairs. ---
    auto *paletteGroup = new QGroupBox(tr("Interface Colors"));
    auto *paletteGrid = new QGridLayout(paletteGroup);
    paletteGrid->setColumnMinimumWidth(2, 24);
    m_paletteColors.resize(paletteRoleEntries().size());
    for (int i = 0; i < paletteRoleEntries().size(); ++i) {
        const int gridRow = i % 7;
        const int col = (i / 7) * 3;
        paletteGrid->addWidget(new QLabel(tr(paletteRoleEntries()[i].label)), gridRow, col);
        paletteGrid->addWidget(makeColorButton(&m_paletteColors[i]), gridRow, col + 1);
    }

    // --- Semantic accents (state badges, chart bars, etc.) ---
    auto *accentsGroup = new QGroupBox(tr("Accent Colors"));
    auto *accentsForm = new QFormLayout(accentsGroup);
    accentsForm->addRow(tr("Primary:"), makeColorButton(&m_theme.accents.primary));
    accentsForm->addRow(tr("Success:"), makeColorButton(&m_theme.accents.success));
    accentsForm->addRow(tr("Warning:"), makeColorButton(&m_theme.accents.warning));
    accentsForm->addRow(tr("Danger:"), makeColorButton(&m_theme.accents.danger));
    accentsForm->addRow(tr("Info:"), makeColorButton(&m_theme.accents.info));

    // --- Text editor page canvas colors ---
    auto *editorGroup = new QGroupBox(tr("Writing Editor Colors"));
    auto *editorForm = new QFormLayout(editorGroup);
    editorForm->addRow(tr("Page background:"), makeColorButton(&m_theme.editor.pageBackground));
    editorForm->addRow(tr("Page border:"), makeColorButton(&m_theme.editor.pageBorder));
    editorForm->addRow(tr("Margin guide:"), makeColorButton(&m_theme.editor.marginGuide));

    auto *colorsRow = new QHBoxLayout;
    colorsRow->addWidget(accentsGroup);
    colorsRow->addWidget(editorGroup);

    auto *scrollContent = new QWidget;
    auto *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->addLayout(headerForm);
    scrollLayout->addWidget(paletteGroup);
    scrollLayout->addLayout(colorsRow);
    scrollLayout->addStretch();

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setWidget(scrollContent);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(scrollArea, 1);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &ThemeEditorDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &ThemeEditorDialog::reject);

    resize(560, 640);
}

QToolButton *ThemeEditorDialog::makeColorButton(QColor *target)
{
    auto *button = new QToolButton;
    button->setFixedSize(48, 24);

    auto refresh = [button, target] {
        button->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid palette(mid);")
                                   .arg(target->isValid() ? target->name() : QStringLiteral("#808080")));
    };
    refresh();

    connect(button, &QToolButton::clicked, this, [this, target, refresh] {
        const QColor chosen = QColorDialog::getColor(*target, this, tr("Choose Color"));
        if (chosen.isValid()) {
            *target = chosen;
            refresh();
        }
    });

    return button;
}

void ThemeEditorDialog::setValues(const Theme &theme)
{
    m_theme = theme;

    m_nameEdit->setText(theme.name);
    m_isDarkCheck->setChecked(theme.isDark);
    m_titleFontCombo->setCurrentFont(QFont(theme.titleFontFamily.isEmpty() ? font().family() : theme.titleFontFamily));
    m_bodyFontCombo->setCurrentFont(QFont(theme.bodyFontFamily.isEmpty() ? font().family() : theme.bodyFontFamily));

    for (int i = 0; i < paletteRoleEntries().size(); ++i)
        m_paletteColors[i] = theme.palette.color(paletteRoleEntries()[i].role);
}

Theme ThemeEditorDialog::values() const
{
    Theme result = m_theme; // carries accents/editor, already edited in place
    result.name = m_nameEdit->text().trimmed();
    result.isDark = m_isDarkCheck->isChecked();
    result.titleFontFamily = m_titleFontCombo->currentFont().family();
    result.bodyFontFamily = m_bodyFontCombo->currentFont().family();

    for (int i = 0; i < paletteRoleEntries().size(); ++i)
        result.palette.setColor(paletteRoleEntries()[i].role, m_paletteColors[i]);

    return result;
}

std::optional<Theme> ThemeEditorDialog::editTheme(QWidget *parent, const QString &dialogTitle, const Theme &initial)
{
    ThemeEditorDialog dialog(parent);
    dialog.setWindowTitle(dialogTitle);
    dialog.setValues(initial);

    while (true) {
        if (dialog.exec() != QDialog::Accepted)
            return std::nullopt;

        if (dialog.m_nameEdit->text().trimmed().isEmpty()) {
            dialog.m_nameEdit->setFocus();
            continue;
        }

        return dialog.values();
    }
}
