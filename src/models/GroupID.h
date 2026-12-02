#pragma once

// One entry per feature tab in the book workspace. Mirrors the C# app's
// GroupID enum (services/proyectmanager/IProyectManager.cs) -- NONE and
// FILES from that enum aren't needed here, everything else is. ExportEpub/
// ExportPdf have no direct C# equivalent: the C# app triggered EPUB/PDF
// generation from pages nested inside its Settings section
// (client/settings/pages/epub-generator.html, pdf-generator.html); here
// each is its own top-level tab (see ExportPage/PdfExportPage) since both
// grew into a full settings-plus-generation workflow of their own.
enum class GroupID
{
    Chapters,
    Characters,
    Locations,
    Workbench,
    Notes,
    Chronology,
    Plots,
    Settings,
    WordCounter,
    ExportEpub,
    ExportPdf,
};
