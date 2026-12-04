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
const QString kCustomWidthMm = QStringLiteral("customWidthMm");
const QString kCustomHeightMm = QStringLiteral("customHeightMm");
const QString kMirrorMargins = QStringLiteral("mirrorMargins");
const QString kBleedMm = QStringLiteral("bleedMm");
const QString kPrintFrontMatter = QStringLiteral("printFrontMatter");
const QString kGroupFrontMatter = QStringLiteral("frontMatter");
const QString kCopyrightNotice = QStringLiteral("copyrightNotice");
const QString kEdition = QStringLiteral("edition");
const QString kLegalDeposit = QStringLiteral("legalDeposit");
const QString kChaptersStartOnRight = QStringLiteral("chaptersStartOnRight");
const QString kPadPageCountTo = QStringLiteral("padPageCountTo");
const QString kChapterDropMm = QStringLiteral("chapterDropMm");
const QString kPageNumberPosition = QStringLiteral("pageNumberPosition");
const QString kHidePageNumberOnChapterOpening = QStringLiteral("hidePageNumberOnChapterOpening");
const QString kRunningHeads = QStringLiteral("runningHeads");
const QString kHyphenate = QStringLiteral("hyphenate");
const QString kHyphenationLanguage = QStringLiteral("hyphenationLanguage");
const QString kWidowOrphanControl = QStringLiteral("widowOrphanControl");
const QString kSceneBreakMark = QStringLiteral("sceneBreakMark");
const QString kNoIndentAfterBreaks = QStringLiteral("noIndentAfterBreaks");
const QString kChapterOpening = QStringLiteral("chapterOpening");
const QString kDropCapLines = QStringLiteral("dropCapLines");
const QString kPdfX4 = QStringLiteral("pdfX4");
const QString kGrayscale = QStringLiteral("grayscale");
const QString kMinimumPageCount = QStringLiteral("minimumPageCount");
const QString kMinimumImageDpi = QStringLiteral("minimumImageDpi");
const QString kGroupCover = QStringLiteral("printCover");
const QString kFrontImagePath = QStringLiteral("frontImagePath");
const QString kBackImagePath = QStringLiteral("backImagePath");
const QString kBackgroundColor = QStringLiteral("backgroundColor");
const QString kTextColor = QStringLiteral("textColor");
const QString kShowBackText = QStringLiteral("showBackText");
const QString kShowSpineText = QStringLiteral("showSpineText");
const QString kSpineTopToBottom = QStringLiteral("spineTopToBottom");
const QString kSpineWidthMm = QStringLiteral("spineWidthMm");
const QString kPaperThicknessMm = QStringLiteral("paperThicknessMm");
const QString kMinSpineTextWidthMm = QStringLiteral("minSpineTextWidthMm");
const QString kReserveBarcodeArea = QStringLiteral("reserveBarcodeArea");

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

QString pdfPageNumberPositionToString(BookSettings::PdfPageNumberPosition position)
{
    switch (position) {
    case BookSettings::PdfPageNumberPosition::BottomCenter:  return QStringLiteral("BOTTOM_CENTER");
    case BookSettings::PdfPageNumberPosition::BottomOutside: return QStringLiteral("BOTTOM_OUTSIDE");
    case BookSettings::PdfPageNumberPosition::TopOutside:    return QStringLiteral("TOP_OUTSIDE");
    }
    return QStringLiteral("BOTTOM_CENTER");
}

BookSettings::PdfPageNumberPosition pdfPageNumberPositionFromString(const QString &str)
{
    if (str == QStringLiteral("BOTTOM_OUTSIDE")) return BookSettings::PdfPageNumberPosition::BottomOutside;
    if (str == QStringLiteral("TOP_OUTSIDE"))    return BookSettings::PdfPageNumberPosition::TopOutside;
    return BookSettings::PdfPageNumberPosition::BottomCenter;
}

QString pdfPageNumberPositionDisplayName(BookSettings::PdfPageNumberPosition position)
{
    switch (position) {
    case BookSettings::PdfPageNumberPosition::BottomCenter:  return BookSettings::tr("Bottom, centered");
    case BookSettings::PdfPageNumberPosition::BottomOutside: return BookSettings::tr("Bottom, outside corner");
    case BookSettings::PdfPageNumberPosition::TopOutside:    return BookSettings::tr("Top, outside corner");
    }
    return BookSettings::tr("Bottom, centered");
}

QString pdfRunningHeadsToString(BookSettings::PdfRunningHeads heads)
{
    switch (heads) {
    case BookSettings::PdfRunningHeads::None:            return QStringLiteral("NONE");
    case BookSettings::PdfRunningHeads::TitleAndChapter: return QStringLiteral("TITLE_AND_CHAPTER");
    case BookSettings::PdfRunningHeads::AuthorAndTitle:  return QStringLiteral("AUTHOR_AND_TITLE");
    }
    return QStringLiteral("NONE");
}

BookSettings::PdfRunningHeads pdfRunningHeadsFromString(const QString &str)
{
    if (str == QStringLiteral("TITLE_AND_CHAPTER")) return BookSettings::PdfRunningHeads::TitleAndChapter;
    if (str == QStringLiteral("AUTHOR_AND_TITLE"))  return BookSettings::PdfRunningHeads::AuthorAndTitle;
    return BookSettings::PdfRunningHeads::None;
}

QString pdfRunningHeadsDisplayName(BookSettings::PdfRunningHeads heads)
{
    switch (heads) {
    case BookSettings::PdfRunningHeads::None:            return BookSettings::tr("None");
    case BookSettings::PdfRunningHeads::TitleAndChapter: return BookSettings::tr("Book title / chapter title");
    case BookSettings::PdfRunningHeads::AuthorAndTitle:  return BookSettings::tr("Author / book title");
    }
    return BookSettings::tr("None");
}

QString pdfChapterOpeningToString(BookSettings::PdfChapterOpening opening)
{
    switch (opening) {
    case BookSettings::PdfChapterOpening::Plain:     return QStringLiteral("PLAIN");
    case BookSettings::PdfChapterOpening::DropCap:   return QStringLiteral("DROP_CAP");
    case BookSettings::PdfChapterOpening::SmallCaps: return QStringLiteral("SMALL_CAPS");
    }
    return QStringLiteral("PLAIN");
}

BookSettings::PdfChapterOpening pdfChapterOpeningFromString(const QString &str)
{
    if (str == QStringLiteral("DROP_CAP"))   return BookSettings::PdfChapterOpening::DropCap;
    if (str == QStringLiteral("SMALL_CAPS")) return BookSettings::PdfChapterOpening::SmallCaps;
    return BookSettings::PdfChapterOpening::Plain;
}

QString pdfChapterOpeningDisplayName(BookSettings::PdfChapterOpening opening)
{
    switch (opening) {
    case BookSettings::PdfChapterOpening::Plain:     return BookSettings::tr("Plain");
    case BookSettings::PdfChapterOpening::DropCap:   return BookSettings::tr("Drop cap");
    case BookSettings::PdfChapterOpening::SmallCaps: return BookSettings::tr("Small caps first line");
    }
    return BookSettings::tr("Plain");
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
    settings.customWidthMm = m_settings.value(kCustomWidthMm, settings.customWidthMm).toDouble();
    settings.customHeightMm = m_settings.value(kCustomHeightMm, settings.customHeightMm).toDouble();
    settings.horizontal = m_settings.value(kHorizontal, settings.horizontal).toBool();
    settings.mirrorMargins = m_settings.value(kMirrorMargins, settings.mirrorMargins).toBool();
    settings.bleedMm = m_settings.value(kBleedMm, settings.bleedMm).toDouble();

    settings.printFrontMatter = m_settings.value(kPrintFrontMatter, settings.printFrontMatter).toBool();
    m_settings.beginGroup(kGroupFrontMatter);
    settings.frontMatter.copyrightNotice = m_settings.value(kCopyrightNotice).toString();
    settings.frontMatter.edition = m_settings.value(kEdition).toString();
    settings.frontMatter.isbn = m_settings.value(kIsbn).toString();
    settings.frontMatter.legalDeposit = m_settings.value(kLegalDeposit).toString();
    settings.frontMatter.publisher = m_settings.value(kPublisher).toString();
    m_settings.endGroup();
    settings.chaptersStartOnRight = m_settings.value(kChaptersStartOnRight, settings.chaptersStartOnRight).toBool();
    settings.padPageCountTo = m_settings.value(kPadPageCountTo, settings.padPageCountTo).toInt();
    settings.chapterDropMm = m_settings.value(kChapterDropMm, settings.chapterDropMm).toDouble();

    settings.pageNumberPosition = pdfPageNumberPositionFromString(
        m_settings.value(kPageNumberPosition, pdfPageNumberPositionToString(settings.pageNumberPosition)).toString());
    settings.hidePageNumberOnChapterOpening
        = m_settings.value(kHidePageNumberOnChapterOpening, settings.hidePageNumberOnChapterOpening).toBool();
    settings.runningHeads = pdfRunningHeadsFromString(
        m_settings.value(kRunningHeads, pdfRunningHeadsToString(settings.runningHeads)).toString());

    settings.hyphenate = m_settings.value(kHyphenate, settings.hyphenate).toBool();
    settings.hyphenationLanguage = m_settings.value(kHyphenationLanguage, settings.hyphenationLanguage).toString();
    settings.widowOrphanControl = m_settings.value(kWidowOrphanControl, settings.widowOrphanControl).toBool();
    settings.sceneBreakMark = m_settings.value(kSceneBreakMark, settings.sceneBreakMark).toString();
    settings.noIndentAfterBreaks = m_settings.value(kNoIndentAfterBreaks, settings.noIndentAfterBreaks).toBool();
    settings.chapterOpening = pdfChapterOpeningFromString(
        m_settings.value(kChapterOpening, pdfChapterOpeningToString(settings.chapterOpening)).toString());
    settings.dropCapLines = m_settings.value(kDropCapLines, settings.dropCapLines).toInt();

    settings.pdfX4 = m_settings.value(kPdfX4, settings.pdfX4).toBool();
    settings.grayscale = m_settings.value(kGrayscale, settings.grayscale).toBool();
    settings.minimumPageCount = m_settings.value(kMinimumPageCount, settings.minimumPageCount).toInt();
    settings.minimumImageDpi = m_settings.value(kMinimumImageDpi, settings.minimumImageDpi).toInt();

    m_settings.beginGroup(kGroupCover);
    BookSettings::PdfCoverSettings &cover = settings.cover;
    cover.outputPath = m_settings.value(kOutputPath).toString();
    cover.frontImagePath = m_settings.value(kFrontImagePath).toString();
    cover.backImagePath = m_settings.value(kBackImagePath).toString();
    cover.backgroundColor = m_settings.value(kBackgroundColor, cover.backgroundColor).toString();
    cover.textColor = m_settings.value(kTextColor, cover.textColor).toString();
    cover.showBackText = m_settings.value(kShowBackText, cover.showBackText).toBool();
    cover.showSpineText = m_settings.value(kShowSpineText, cover.showSpineText).toBool();
    cover.spineTopToBottom = m_settings.value(kSpineTopToBottom, cover.spineTopToBottom).toBool();
    cover.spineWidthMm = m_settings.value(kSpineWidthMm, cover.spineWidthMm).toDouble();
    cover.paperThicknessMm = m_settings.value(kPaperThicknessMm, cover.paperThicknessMm).toDouble();
    cover.minSpineTextWidthMm = m_settings.value(kMinSpineTextWidthMm, cover.minSpineTextWidthMm).toDouble();
    cover.bleedMm = m_settings.value(kBleedMm, cover.bleedMm).toDouble();
    cover.reserveBarcodeArea = m_settings.value(kReserveBarcodeArea, cover.reserveBarcodeArea).toBool();
    cover.minimumImageDpi = m_settings.value(kMinimumImageDpi, cover.minimumImageDpi).toInt();
    m_settings.endGroup();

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
    m_settings.setValue(kCustomWidthMm, settings.customWidthMm);
    m_settings.setValue(kCustomHeightMm, settings.customHeightMm);
    m_settings.setValue(kHorizontal, settings.horizontal);
    m_settings.setValue(kMirrorMargins, settings.mirrorMargins);
    m_settings.setValue(kBleedMm, settings.bleedMm);

    m_settings.setValue(kPrintFrontMatter, settings.printFrontMatter);
    m_settings.beginGroup(kGroupFrontMatter);
    m_settings.setValue(kCopyrightNotice, settings.frontMatter.copyrightNotice);
    m_settings.setValue(kEdition, settings.frontMatter.edition);
    m_settings.setValue(kIsbn, settings.frontMatter.isbn);
    m_settings.setValue(kLegalDeposit, settings.frontMatter.legalDeposit);
    m_settings.setValue(kPublisher, settings.frontMatter.publisher);
    m_settings.endGroup();
    m_settings.setValue(kChaptersStartOnRight, settings.chaptersStartOnRight);
    m_settings.setValue(kPadPageCountTo, settings.padPageCountTo);
    m_settings.setValue(kChapterDropMm, settings.chapterDropMm);

    m_settings.setValue(kPageNumberPosition, pdfPageNumberPositionToString(settings.pageNumberPosition));
    m_settings.setValue(kHidePageNumberOnChapterOpening, settings.hidePageNumberOnChapterOpening);
    m_settings.setValue(kRunningHeads, pdfRunningHeadsToString(settings.runningHeads));

    m_settings.setValue(kHyphenate, settings.hyphenate);
    m_settings.setValue(kHyphenationLanguage, settings.hyphenationLanguage);
    m_settings.setValue(kWidowOrphanControl, settings.widowOrphanControl);
    m_settings.setValue(kSceneBreakMark, settings.sceneBreakMark);
    m_settings.setValue(kNoIndentAfterBreaks, settings.noIndentAfterBreaks);
    m_settings.setValue(kChapterOpening, pdfChapterOpeningToString(settings.chapterOpening));
    m_settings.setValue(kDropCapLines, settings.dropCapLines);

    m_settings.setValue(kPdfX4, settings.pdfX4);
    m_settings.setValue(kGrayscale, settings.grayscale);
    m_settings.setValue(kMinimumPageCount, settings.minimumPageCount);
    m_settings.setValue(kMinimumImageDpi, settings.minimumImageDpi);

    m_settings.beginGroup(kGroupCover);
    const BookSettings::PdfCoverSettings &cover = settings.cover;
    m_settings.setValue(kOutputPath, cover.outputPath);
    m_settings.setValue(kFrontImagePath, cover.frontImagePath);
    m_settings.setValue(kBackImagePath, cover.backImagePath);
    m_settings.setValue(kBackgroundColor, cover.backgroundColor);
    m_settings.setValue(kTextColor, cover.textColor);
    m_settings.setValue(kShowBackText, cover.showBackText);
    m_settings.setValue(kShowSpineText, cover.showSpineText);
    m_settings.setValue(kSpineTopToBottom, cover.spineTopToBottom);
    m_settings.setValue(kSpineWidthMm, cover.spineWidthMm);
    m_settings.setValue(kPaperThicknessMm, cover.paperThicknessMm);
    m_settings.setValue(kMinSpineTextWidthMm, cover.minSpineTextWidthMm);
    m_settings.setValue(kBleedMm, cover.bleedMm);
    m_settings.setValue(kReserveBarcodeArea, cover.reserveBarcodeArea);
    m_settings.setValue(kMinimumImageDpi, cover.minimumImageDpi);
    m_settings.endGroup();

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
