#include "BookSettings.h"

#include "../logger/Logger.h"

namespace {

const QString kGroupPdf = QStringLiteral("pdf");
const QString kGroupEpub = QStringLiteral("epub");
const QString kGroupWordCount = QStringLiteral("wordCount");

const QString kOutputPath = QStringLiteral("outputPath");
const QString kPageFormat = QStringLiteral("pageFormat");
const QString kHorizontal = QStringLiteral("horizontal");
const QString kAppendIndex = QStringLiteral("appendIndex");
const QString kColumns = QStringLiteral("columns");
const QString kCoverPath = QStringLiteral("coverPath");
const QString kCharsPerWord = QStringLiteral("charsPerWord");
const QString kCharsPerPage = QStringLiteral("charsPerPage");
const QString kFirstLineIndentEm = QStringLiteral("firstLineIndentEm");
const QString kFontFamily = QStringLiteral("fontFamily");
const QString kFontPointSize = QStringLiteral("fontPointSize");
const QString kColor = QStringLiteral("color");
const QString kTextAlign = QStringLiteral("textAlign");
const QString kBold = QStringLiteral("bold");
const QString kItalic = QStringLiteral("italic");
const QString kGroupTitleStyle = QStringLiteral("titleStyle");
const QString kGroupHeadingStyle = QStringLiteral("headingStyle");
const QString kGroupBodyStyle = QStringLiteral("bodyStyle");
const QString kGroupMargins = QStringLiteral("margins");
const QString kMarginTop = QStringLiteral("topPercent");
const QString kMarginBottom = QStringLiteral("bottomPercent");
const QString kMarginLeft = QStringLiteral("leftPercent");
const QString kMarginRight = QStringLiteral("rightPercent");
const QString kLineHeight = QStringLiteral("lineHeight");
const QString kParagraphSpacingEm = QStringLiteral("paragraphSpacingEm");
const QString kLanguage = QStringLiteral("language");
const QString kPublisher = QStringLiteral("publisher");
const QString kRights = QStringLiteral("rights");
const QString kIsbn = QStringLiteral("isbn");
const QString kIdentifierUuid = QStringLiteral("identifierUuid");
const QString kMarginTopPoints = QStringLiteral("topPoints");
const QString kMarginBottomPoints = QStringLiteral("bottomPoints");
const QString kMarginLeftPoints = QStringLiteral("leftPoints");
const QString kMarginRightPoints = QStringLiteral("rightPoints");
const QString kShowCreationDate = QStringLiteral("showCreationDate");
const QString kFirstLineIndentPoints = QStringLiteral("firstLineIndentPoints");
const QString kParagraphSpacingPoints = QStringLiteral("paragraphSpacingPoints");
const QString kPageNumberStyle = QStringLiteral("pageNumberStyle");

}

QString pdfPageNumberStyleToString(BookSettings::PdfPageNumberStyle style)
{
    switch (style) {
    case BookSettings::PdfPageNumberStyle::None:         return QStringLiteral("NONE");
    case BookSettings::PdfPageNumberStyle::Number:       return QStringLiteral("NUMBER");
    case BookSettings::PdfPageNumberStyle::PageOfTotal:  return QStringLiteral("PAGE_OF_TOTAL");
    case BookSettings::PdfPageNumberStyle::Dashed:       return QStringLiteral("DASHED");
    }
    return QStringLiteral("DASHED");
}

BookSettings::PdfPageNumberStyle pdfPageNumberStyleFromString(const QString &str)
{
    if (str == QStringLiteral("NONE"))          return BookSettings::PdfPageNumberStyle::None;
    if (str == QStringLiteral("NUMBER"))        return BookSettings::PdfPageNumberStyle::Number;
    if (str == QStringLiteral("PAGE_OF_TOTAL")) return BookSettings::PdfPageNumberStyle::PageOfTotal;
    return BookSettings::PdfPageNumberStyle::Dashed;
}

QString pdfPageNumberStyleDisplayName(BookSettings::PdfPageNumberStyle style)
{
    switch (style) {
    case BookSettings::PdfPageNumberStyle::None:        return BookSettings::tr("None");
    case BookSettings::PdfPageNumberStyle::Number:      return BookSettings::tr("Number only (1)");
    case BookSettings::PdfPageNumberStyle::PageOfTotal: return BookSettings::tr("Page X of Y");
    case BookSettings::PdfPageNumberStyle::Dashed:      return BookSettings::tr("Dashed (— 1 —)");
    }
    return BookSettings::tr("Dashed (— 1 —)");
}

// Reads/writes one EpubTextStyle as a nested group under whatever group is
// currently open (title/heading/body each get their own) -- shared by
// epub()/setEpub() so the six fields per role aren't spelled out three
// times over.
static BookSettings::EpubTextStyle readEpubTextStyle(QSettings &settings, const QString &group,
                                                       const BookSettings::EpubTextStyle &defaults)
{
    BookSettings::EpubTextStyle style;
    settings.beginGroup(group);
    style.fontFamily = settings.value(kFontFamily, defaults.fontFamily).toString();
    style.fontPointSize = settings.value(kFontPointSize, defaults.fontPointSize).toInt();
    style.color = settings.value(kColor, defaults.color).toString();
    style.textAlign = settings.value(kTextAlign, defaults.textAlign).toString();
    style.bold = settings.value(kBold, defaults.bold).toBool();
    style.italic = settings.value(kItalic, defaults.italic).toBool();
    settings.endGroup();
    return style;
}

static void writeEpubTextStyle(QSettings &settings, const QString &group, const BookSettings::EpubTextStyle &style)
{
    settings.beginGroup(group);
    settings.setValue(kFontFamily, style.fontFamily);
    settings.setValue(kFontPointSize, style.fontPointSize);
    settings.setValue(kColor, style.color);
    settings.setValue(kTextAlign, style.textAlign);
    settings.setValue(kBold, style.bold);
    settings.setValue(kItalic, style.italic);
    settings.endGroup();
}

// Same idea as read/writeEpubTextStyle, for PdfTextStyle -- kept as a
// parallel pair rather than shared/templated since the two structs, while
// currently identical in shape, are deliberately independent types (see
// BookSettings.h's own doc comment).
static BookSettings::PdfTextStyle readPdfTextStyle(QSettings &settings, const QString &group,
                                                     const BookSettings::PdfTextStyle &defaults)
{
    BookSettings::PdfTextStyle style;
    settings.beginGroup(group);
    style.fontFamily = settings.value(kFontFamily, defaults.fontFamily).toString();
    style.fontPointSize = settings.value(kFontPointSize, defaults.fontPointSize).toInt();
    style.color = settings.value(kColor, defaults.color).toString();
    style.textAlign = settings.value(kTextAlign, defaults.textAlign).toString();
    style.bold = settings.value(kBold, defaults.bold).toBool();
    style.italic = settings.value(kItalic, defaults.italic).toBool();
    settings.endGroup();
    return style;
}

static void writePdfTextStyle(QSettings &settings, const QString &group, const BookSettings::PdfTextStyle &style)
{
    settings.beginGroup(group);
    settings.setValue(kFontFamily, style.fontFamily);
    settings.setValue(kFontPointSize, style.fontPointSize);
    settings.setValue(kColor, style.color);
    settings.setValue(kTextAlign, style.textAlign);
    settings.setValue(kBold, style.bold);
    settings.setValue(kItalic, style.italic);
    settings.endGroup();
}

BookSettings::BookSettings(const QString &contentDir)
    : m_settings(contentDir + QStringLiteral("/settings.ini"), QSettings::IniFormat)
{
}

void BookSettings::syncAndCheckStatus()
{
    m_settings.sync();
    if (m_settings.status() != QSettings::NoError)
        qCWarning(lcBookSettings) << "Failed to write book settings file:" << m_settings.fileName()
                                   << "status:" << m_settings.status();
}

BookSettings::PdfSettings BookSettings::pdf() const
{
    PdfSettings settings;

    m_settings.beginGroup(kGroupPdf);
    settings.outputPath = m_settings.value(kOutputPath).toString();
    settings.appendIndex = m_settings.value(kAppendIndex, settings.appendIndex).toBool();
    settings.coverPath = m_settings.value(kCoverPath).toString();
    settings.showCreationDate = m_settings.value(kShowCreationDate, settings.showCreationDate).toBool();

    settings.pageFormat = m_settings.value(kPageFormat, settings.pageFormat).toString();
    settings.horizontal = m_settings.value(kHorizontal, settings.horizontal).toBool();

    m_settings.beginGroup(kGroupMargins);
    settings.margins.topPoints = m_settings.value(kMarginTopPoints, settings.margins.topPoints).toDouble();
    settings.margins.bottomPoints = m_settings.value(kMarginBottomPoints, settings.margins.bottomPoints).toDouble();
    settings.margins.leftPoints = m_settings.value(kMarginLeftPoints, settings.margins.leftPoints).toDouble();
    settings.margins.rightPoints = m_settings.value(kMarginRightPoints, settings.margins.rightPoints).toDouble();
    m_settings.endGroup();

    settings.firstLineIndentPoints = m_settings.value(kFirstLineIndentPoints, settings.firstLineIndentPoints).toDouble();
    settings.paragraphSpacingPoints = m_settings.value(kParagraphSpacingPoints, settings.paragraphSpacingPoints).toDouble();
    settings.pageNumberStyle = pdfPageNumberStyleFromString(
        m_settings.value(kPageNumberStyle, pdfPageNumberStyleToString(settings.pageNumberStyle)).toString());

    settings.titleStyle = readPdfTextStyle(m_settings, kGroupTitleStyle, settings.titleStyle);
    settings.headingStyle = readPdfTextStyle(m_settings, kGroupHeadingStyle, settings.headingStyle);
    settings.bodyStyle = readPdfTextStyle(m_settings, kGroupBodyStyle, settings.bodyStyle);
    m_settings.endGroup();

    return settings;
}

void BookSettings::setPdf(const PdfSettings &settings)
{
    m_settings.beginGroup(kGroupPdf);
    m_settings.setValue(kOutputPath, settings.outputPath);
    m_settings.setValue(kAppendIndex, settings.appendIndex);
    m_settings.setValue(kCoverPath, settings.coverPath);
    m_settings.setValue(kShowCreationDate, settings.showCreationDate);

    m_settings.setValue(kPageFormat, settings.pageFormat);
    m_settings.setValue(kHorizontal, settings.horizontal);

    m_settings.beginGroup(kGroupMargins);
    m_settings.setValue(kMarginTopPoints, settings.margins.topPoints);
    m_settings.setValue(kMarginBottomPoints, settings.margins.bottomPoints);
    m_settings.setValue(kMarginLeftPoints, settings.margins.leftPoints);
    m_settings.setValue(kMarginRightPoints, settings.margins.rightPoints);
    m_settings.endGroup();

    m_settings.setValue(kFirstLineIndentPoints, settings.firstLineIndentPoints);
    m_settings.setValue(kParagraphSpacingPoints, settings.paragraphSpacingPoints);
    m_settings.setValue(kPageNumberStyle, pdfPageNumberStyleToString(settings.pageNumberStyle));

    writePdfTextStyle(m_settings, kGroupTitleStyle, settings.titleStyle);
    writePdfTextStyle(m_settings, kGroupHeadingStyle, settings.headingStyle);
    writePdfTextStyle(m_settings, kGroupBodyStyle, settings.bodyStyle);
    m_settings.endGroup();

    syncAndCheckStatus();
}

BookSettings::EpubSettings BookSettings::epub() const
{
    EpubSettings settings;

    m_settings.beginGroup(kGroupEpub);
    settings.outputPath = m_settings.value(kOutputPath).toString();
    settings.appendIndex = m_settings.value(kAppendIndex, settings.appendIndex).toBool();
    settings.coverPath = m_settings.value(kCoverPath).toString();

    m_settings.beginGroup(kGroupMargins);
    settings.margins.topPercent = m_settings.value(kMarginTop, settings.margins.topPercent).toDouble();
    settings.margins.bottomPercent = m_settings.value(kMarginBottom, settings.margins.bottomPercent).toDouble();
    settings.margins.leftPercent = m_settings.value(kMarginLeft, settings.margins.leftPercent).toDouble();
    settings.margins.rightPercent = m_settings.value(kMarginRight, settings.margins.rightPercent).toDouble();
    m_settings.endGroup();

    settings.lineHeight = m_settings.value(kLineHeight, settings.lineHeight).toDouble();
    settings.paragraphSpacingEm = m_settings.value(kParagraphSpacingEm, settings.paragraphSpacingEm).toDouble();
    settings.firstLineIndentEm = m_settings.value(kFirstLineIndentEm, settings.firstLineIndentEm).toDouble();

    settings.language = m_settings.value(kLanguage, settings.language).toString();
    settings.publisher = m_settings.value(kPublisher).toString();
    settings.rights = m_settings.value(kRights).toString();
    settings.isbn = m_settings.value(kIsbn).toString();
    settings.identifierUuid = m_settings.value(kIdentifierUuid).toString();

    settings.titleStyle = readEpubTextStyle(m_settings, kGroupTitleStyle, settings.titleStyle);
    settings.headingStyle = readEpubTextStyle(m_settings, kGroupHeadingStyle, settings.headingStyle);
    settings.bodyStyle = readEpubTextStyle(m_settings, kGroupBodyStyle, settings.bodyStyle);
    m_settings.endGroup();

    return settings;
}

void BookSettings::setEpub(const EpubSettings &settings)
{
    m_settings.beginGroup(kGroupEpub);
    m_settings.setValue(kOutputPath, settings.outputPath);
    m_settings.setValue(kAppendIndex, settings.appendIndex);
    m_settings.setValue(kCoverPath, settings.coverPath);

    m_settings.beginGroup(kGroupMargins);
    m_settings.setValue(kMarginTop, settings.margins.topPercent);
    m_settings.setValue(kMarginBottom, settings.margins.bottomPercent);
    m_settings.setValue(kMarginLeft, settings.margins.leftPercent);
    m_settings.setValue(kMarginRight, settings.margins.rightPercent);
    m_settings.endGroup();

    m_settings.setValue(kLineHeight, settings.lineHeight);
    m_settings.setValue(kParagraphSpacingEm, settings.paragraphSpacingEm);
    m_settings.setValue(kFirstLineIndentEm, settings.firstLineIndentEm);

    m_settings.setValue(kLanguage, settings.language);
    m_settings.setValue(kPublisher, settings.publisher);
    m_settings.setValue(kRights, settings.rights);
    m_settings.setValue(kIsbn, settings.isbn);
    m_settings.setValue(kIdentifierUuid, settings.identifierUuid);

    writeEpubTextStyle(m_settings, kGroupTitleStyle, settings.titleStyle);
    writeEpubTextStyle(m_settings, kGroupHeadingStyle, settings.headingStyle);
    writeEpubTextStyle(m_settings, kGroupBodyStyle, settings.bodyStyle);
    m_settings.endGroup();

    syncAndCheckStatus();
}

BookSettings::WordCountSettings BookSettings::wordCount() const
{
    WordCountSettings settings;

    m_settings.beginGroup(kGroupWordCount);
    settings.charsPerWord = m_settings.value(kCharsPerWord, settings.charsPerWord).toDouble();
    settings.charsPerPage = m_settings.value(kCharsPerPage, settings.charsPerPage).toDouble();
    m_settings.endGroup();

    return settings;
}

void BookSettings::setWordCount(const WordCountSettings &settings)
{
    m_settings.beginGroup(kGroupWordCount);
    m_settings.setValue(kCharsPerWord, settings.charsPerWord);
    m_settings.setValue(kCharsPerPage, settings.charsPerPage);
    m_settings.endGroup();

    syncAndCheckStatus();
}
