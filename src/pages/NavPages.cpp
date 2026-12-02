#include "NavPages.h"

QVector<NavPageInfo> NavPages::all()
{
    return {
        { GroupID::Chapters,   QStringLiteral(":/icons/chapters.svg"),   tr("Book Content") },
        { GroupID::Characters, QStringLiteral(":/icons/characters.svg"), tr("Characters") },
        { GroupID::Locations,  QStringLiteral(":/icons/locations.svg"),  tr("Locations") },
        { GroupID::Notes,      QStringLiteral(":/icons/notes.svg"),      tr("Notes") },
        { GroupID::Chronology, QStringLiteral(":/icons/chronology.svg"), tr("Chronology") },
        { GroupID::Plots,      QStringLiteral(":/icons/plots.svg"),      tr("Plots") },
        { GroupID::Workbench,  QStringLiteral(":/icons/workbench.svg"),  tr("Workbench") },
        { GroupID::WordCounter,QStringLiteral(":/icons/wordcounter.svg"),tr("Word Counter") },
        { GroupID::ExportEpub, QStringLiteral(":/icons/export-epub.svg"),tr("EPUB") },
        { GroupID::ExportPdf,  QStringLiteral(":/icons/export-pdf.svg"), tr("PDF") },
        { GroupID::Settings,   QStringLiteral(":/icons/settings.svg"),   tr("Settings") },
    };
}
