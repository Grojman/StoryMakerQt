#pragma once

#include <QString>

// Real counts over a rich-text field's Markdown source (see
// docs/decisions.md on why every rich-text field is stored as Markdown).
// Pure string logic -- no widgets, no file I/O -- so it can be unit-tested
// (see tests/).
namespace TextStats {

// `markdown` with its markup removed: heading/quote/list prefixes, emphasis
// markers, backslash escapes, horizontal rules, and the URL half of links
// and images. What is left is the prose a reader would actually see.
QString plainTextFromMarkdown(const QString &markdown);

// Number of words in `plainText`. A word is a run of letters/digits, with
// apostrophes and hyphens allowed inside it ("don't", "well-known" are one
// word each). Scripts written without spaces between words (Chinese,
// Japanese, Thai) are not segmented.
int countWords(const QString &plainText);

// countWords(plainTextFromMarkdown(markdown)).
int countWordsInMarkdown(const QString &markdown);

}
