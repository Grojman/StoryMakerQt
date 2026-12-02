#include "SettingsPage.h"

#include "AppearancePanel.h"
#include "BookInfoPanel.h"
#include "FieldTemplateEditor.h"
#include "../../services/appsettings/AppSettings.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/languagemanager/LanguageManager.h"
#include "../../services/spellchecker/SpellChecker.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QVBoxLayout>

SettingsPage::SettingsPage(BookSession &session, AppSettings &appSettings, ThemeManager &themeManager,
                            LanguageManager &languageManager, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_appSettings(appSettings)
{
    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText(tr("Search settings..."));
    m_searchEdit->setClearButtonEnabled(true);

    m_searchResults = new QListWidget;
    m_searchResults->setVisible(false);
    m_searchResults->setMaximumHeight(160);

    m_categoryList = new QListWidget;
    m_categoryList->setMaximumWidth(180);

    m_stack = new QStackedWidget;

    auto *splitter = new QSplitter;
    splitter->addWidget(m_categoryList);
    splitter->addWidget(m_stack);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 160, 640 });

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_searchEdit);
    mainLayout->addWidget(m_searchResults);
    mainLayout->addWidget(splitter, 1);

    connect(m_categoryList, &QListWidget::currentRowChanged, this, &SettingsPage::onCategoryChanged);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &SettingsPage::onSearchTextChanged);
    connect(m_searchResults, &QListWidget::itemActivated, this, &SettingsPage::onSearchResultActivated);
    connect(m_searchResults, &QListWidget::itemClicked, this, &SettingsPage::onSearchResultActivated);

    auto *appearancePanel = new AppearancePanel(themeManager, appSettings);
    addCategory(tr("Appearance"), appearancePanel, appearancePanel->searchEntries());
    addCategory(tr("Fonts"), makeFontsPanel());
    addCategory(tr("Language"), makeLanguagePanel(languageManager));
    addCategory(tr("Autosave"), makeAutosavePanel());
    addCategory(tr("Templates"), makeTemplatesPanel());

    auto *bookInfoPanel = new BookInfoPanel(session);
    addCategory(tr("Book Info"), bookInfoPanel, bookInfoPanel->searchEntries());

    m_categoryList->setCurrentRow(0);
}

void SettingsPage::addCategory(const QString &label, QWidget *panel, QVector<SettingsSearchEntry> entries)
{
    const int index = m_stack->addWidget(panel);
    m_categoryList->addItem(label);

    for (const SettingsSearchEntry &entry : entries)
        m_searchIndex.append({ entry, index });
}

void SettingsPage::onCategoryChanged(int row)
{
    if (row >= 0)
        m_stack->setCurrentIndex(row);
}

void SettingsPage::onSearchTextChanged(const QString &text)
{
    m_searchResults->clear();

    if (text.trimmed().isEmpty()) {
        m_searchResults->setVisible(false);
        return;
    }

    for (int i = 0; i < m_searchIndex.size(); ++i) {
        if (m_searchIndex[i].entry.label.contains(text, Qt::CaseInsensitive)) {
            auto *item = new QListWidgetItem(m_searchIndex[i].entry.label);
            item->setData(Qt::UserRole, i);
            m_searchResults->addItem(item);
        }
    }

    m_searchResults->setVisible(m_searchResults->count() > 0);
}

void SettingsPage::onSearchResultActivated(QListWidgetItem *item)
{
    const int index = item->data(Qt::UserRole).toInt();
    if (index < 0 || index >= m_searchIndex.size())
        return;

    const IndexedSearchEntry &target = m_searchIndex[index];
    m_categoryList->setCurrentRow(target.categoryIndex);
    if (target.entry.widget)
        target.entry.widget->setFocus();

    m_searchEdit->clear();
    m_searchResults->setVisible(false);
}

QWidget *SettingsPage::makeFontsPanel()
{
    const auto currentSizes = m_appSettings.fontSizes();

    auto *note = new QLabel(tr("Changes apply immediately, everywhere in the program -- no restart needed."));
    note->setWordWrap(true);

    auto *uiSizeSpin = new QSpinBox;
    uiSizeSpin->setRange(6, 32);
    uiSizeSpin->setValue(currentSizes.uiPointSize > 0 ? currentSizes.uiPointSize : QApplication::font().pointSize());
    uiSizeSpin->setSuffix(tr(" pt"));

    auto *editorSizeSpin = new QSpinBox;
    editorSizeSpin->setRange(6, 48);
    editorSizeSpin->setValue(currentSizes.editorPointSize > 0
        ? currentSizes.editorPointSize
        : QApplication::font("QTextEdit").pointSize());
    editorSizeSpin->setSuffix(tr(" pt"));

    auto *form = new QFormLayout;
    form->addRow(tr("Interface text size:"), uiSizeSpin);
    form->addRow(tr("Writing editor text size:"), editorSizeSpin);

    auto applyAndPersist = [this, uiSizeSpin, editorSizeSpin] {
        AppSettings::FontSizes sizes;
        sizes.uiPointSize = uiSizeSpin->value();
        sizes.editorPointSize = editorSizeSpin->value();
        m_appSettings.setFontSizes(sizes);
        AppSettings::applyFontSizes(sizes);
    };
    connect(uiSizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, applyAndPersist);
    connect(editorSizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, applyAndPersist);

    auto *panel = new QWidget;
    auto *layout = new QVBoxLayout(panel);
    layout->addWidget(note);
    layout->addLayout(form);
    layout->addStretch();

    return panel;
}

QWidget *SettingsPage::makeLanguagePanel(LanguageManager &languageManager)
{
    auto *combo = new QComboBox;
    const auto languages = languageManager.availableLanguages();
    for (const auto &language : languages)
        combo->addItem(language.nativeName, language.catalogName);

    int currentIndex = 0;
    for (int i = 0; i < languages.size(); ++i) {
        if (languages[i].locale.language() == languageManager.currentLanguage().language()) {
            currentIndex = i;
            break;
        }
    }
    combo->setCurrentIndex(currentIndex);

    auto *note = new QLabel(
        tr("Only English ships with this build unless translation catalogs (.qm files) are installed "
           "alongside the program -- see the \"translations\" folder next to the executable. Already-open "
           "pages keep their current text until StoryMaker restarts; you'll be offered to do that "
           "automatically right after picking a language below."));
    note->setWordWrap(true);

    auto *form = new QFormLayout;
    form->addRow(tr("Interface language:"), combo);

    // Spelling is independent of the interface language: a writer may well
    // run the app in English and write in Spanish.
    auto *spellCombo = new QComboBox;
    auto *spellNote = new QLabel;
    spellNote->setWordWrap(true);
    if (SpellChecker::isAvailable()) {
        spellCombo->addItem(tr("Off"), QLatin1String(AppSettings::kSpellCheckOff));
        for (const auto &dictionary : SpellChecker::instance().availableDictionaries())
            spellCombo->addItem(dictionary.displayName, dictionary.code);
        spellCombo->setCurrentIndex(qMax(0, spellCombo->findData(SpellChecker::instance().language())));
        spellNote->setText(spellCombo->count() > 1
            ? tr("Misspelled words are underlined as you write; right-click one for suggestions. "
                 "Applies immediately.")
            : tr("No spelling dictionaries were found on this computer. Install Hunspell dictionaries "
                 "(a pair of .aff and .dic files per language) system-wide, or copy them into: %1")
                .arg(QDir::toNativeSeparators(QFileInfo(SpellChecker::personalDictionaryPath()).absolutePath())));
    } else {
        spellCombo->addItem(tr("Off"));
        spellCombo->setEnabled(false);
        spellNote->setText(tr("Spell checking is not available in this build of StoryMaker."));
    }
    form->addRow(tr("Spell checking:"), spellCombo);

    connect(spellCombo, QOverload<int>::of(&QComboBox::activated), this, [this, spellCombo](int index) {
        const QString code = spellCombo->itemData(index).toString();
        const bool off = code == QLatin1String(AppSettings::kSpellCheckOff);
        if (!SpellChecker::instance().setLanguage(off ? QString() : code)) {
            QMessageBox::warning(this, tr("Spell Checking"),
                tr("Could not load the spelling dictionary for \"%1\".").arg(spellCombo->itemText(index)));
            return;
        }
        m_appSettings.setSpellCheckLanguage(code);
    });

    connect(combo, QOverload<int>::of(&QComboBox::activated), this, [this, &languageManager, languages](int index) {
        if (index < 0 || index >= languages.size())
            return;

        const auto &language = languages[index];
        if (!languageManager.setLanguage(language)) {
            QMessageBox::warning(this, tr("Language"),
                tr("Could not load the translation catalog for \"%1\".").arg(language.nativeName));
            return;
        }
        m_appSettings.setLanguageCatalog(language.catalogName);

        const auto choice = QMessageBox::question(this, tr("Restart StoryMaker?"),
            tr("StoryMaker needs to restart to show \"%1\" everywhere. Restart now?").arg(language.nativeName),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (choice == QMessageBox::Yes)
            emit restartRequested();
    });

    auto *panel = new QWidget;
    auto *layout = new QVBoxLayout(panel);
    layout->addLayout(form);
    layout->addWidget(note);
    layout->addWidget(spellNote);
    layout->addStretch();

    return panel;
}

QWidget *SettingsPage::makeAutosavePanel()
{
    auto *enabledCheck = new QCheckBox(tr("Automatically save changes while editing"));
    enabledCheck->setChecked(m_appSettings.autosaveEnabled());

    auto *delaySpin = new QSpinBox;
    delaySpin->setRange(1, 120);
    delaySpin->setSuffix(tr(" s"));
    delaySpin->setValue(m_appSettings.autosaveDelaySeconds());
    delaySpin->setEnabled(enabledCheck->isChecked());

    auto *note = new QLabel(
        tr("When enabled, any unsaved edit to the book (any page, not just chapters) is written to disk "
           "automatically once editing pauses for the delay below -- the same Save used by the toolbar button "
           "and Ctrl+S, just triggered on a timer instead of by hand."));
    note->setWordWrap(true);

    auto *form = new QFormLayout;
    form->addRow(tr("Save after:"), delaySpin);

    connect(enabledCheck, &QCheckBox::toggled, this, [this, delaySpin](bool checked) {
        m_appSettings.setAutosaveEnabled(checked);
        delaySpin->setEnabled(checked);
    });
    connect(delaySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_appSettings.setAutosaveDelaySeconds(value);
    });

    auto *panel = new QWidget;
    auto *layout = new QVBoxLayout(panel);
    layout->addWidget(enabledCheck);
    layout->addLayout(form);
    layout->addWidget(note);
    layout->addStretch();

    return panel;
}

QWidget *SettingsPage::makeTemplatesPanel()
{
    auto *characterEditor = new FieldTemplateEditor(m_session, FieldTemplateEditor::Kind::Character);
    auto *locationEditor = new FieldTemplateEditor(m_session, FieldTemplateEditor::Kind::Location);

    for (const SettingsSearchEntry &entry : characterEditor->searchEntries())
        m_searchIndex.append({ entry, m_stack->count() }); // Templates is about to be addCategory()'d at this index
    for (const SettingsSearchEntry &entry : locationEditor->searchEntries())
        m_searchIndex.append({ entry, m_stack->count() });

    auto *tabs = new QTabWidget;
    tabs->addTab(characterEditor, tr("Character Templates"));
    tabs->addTab(locationEditor, tr("Location Templates"));
    return tabs;
}
