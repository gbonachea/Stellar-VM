#pragma once

#include <QByteArray>
#include <QIcon>
#include <QPixmap>

namespace stellar::ui {

enum class Glyph {
    Add, Play, Power, Pause, Save, Gear, Camera, Trash, Monitor, Info,
    Storage, Network, Refresh, Fullscreen, Close, Search
};

inline QIcon icon(Glyph glyph, const QByteArray &color = "#d4daff") {
    const char *art = "";
    switch (glyph) {
    case Glyph::Add: art = R"(<path d="M12 4v16M4 12h16"/>)"; break;
    case Glyph::Play: art = R"(<path fill="currentColor" d="M7 3.7v16.6L20 12Z"/>)"; break;
    case Glyph::Power: art = R"(<path d="M12 2v9M6.3 5.5a8.5 8.5 0 1 0 11.4 0"/>)"; break;
    case Glyph::Pause: art = R"(<rect fill="currentColor" x="6" y="4" width="3" height="16" rx="1"/><rect fill="currentColor" x="15" y="4" width="3" height="16" rx="1"/>)"; break;
    case Glyph::Save: art = R"(<path d="M4 3h13l3 3v15H4zM8 3v6h8V3M8 21v-7h8v7"/>)"; break;
    case Glyph::Gear: art = R"(<path fill="currentColor" fill-rule="evenodd" stroke="none" d="m10 1-1 3-2 1-3-1-2 4 2 2v3l-2 2 2 4 3-1 2 1 1 3h4l1-3 2-1 3 1 2-4-2-2v-3l2-2-2-4-3 1-2-1-1-3zm2 6a4.5 4.5 0 1 1 0 9 4.5 4.5 0 1 1 0-9z"/>)"; break;
    case Glyph::Camera: art = R"(<path d="M2 7h5l2-3h6l2 3h5v13H2z"/><circle cx="12" cy="13" r="4"/>)"; break;
    case Glyph::Trash: art = R"(<path d="M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7"/>)"; break;
    case Glyph::Monitor: art = R"(<rect x="2" y="4" width="20" height="14" rx="2"/><path d="M8 22h8m-4-4v4"/>)"; break;
    case Glyph::Info: art = R"(<circle cx="12" cy="12" r="9"/><path d="M12 11v6m0-10v.1"/>)"; break;
    case Glyph::Storage: art = R"(<ellipse cx="12" cy="5.5" rx="8" ry="3"/><path d="M4 6v12c0 4 16 4 16 0V6M4 12c0 4 16 4 16 0"/>)"; break;
    case Glyph::Network: art = R"(<rect x="9" y="2" width="6" height="6" rx="1"/><rect x="2" y="16" width="6" height="6" rx="1"/><rect x="16" y="16" width="6" height="6" rx="1"/><path d="M12 8v4m-7 4v-4h14v4"/>)"; break;
    case Glyph::Refresh: art = R"(<path d="M20 10a8 8 0 0 0-14-4L3 9m0-5v5h5m-4 5a8 8 0 0 0 14 4l3-3m0 5v-5h-5"/>)"; break;
    case Glyph::Fullscreen: art = R"(<path d="M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6"/>)"; break;
    case Glyph::Close: art = R"(<path d="m5 5 14 14M19 5 5 19"/>)"; break;
    case Glyph::Search: art = R"(<circle cx="10" cy="10" r="6"/><path d="m15 15 5 5"/>)"; break;
    }
    QIcon result;
    for (const auto &size : {20, 24, 32, 40, 48}) {
        const auto pixels = QByteArray::number(size);
        QByteArray shape(art);
        shape.replace("currentColor", color);
        const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' width='" + pixels
            + "' height='" + pixels + "' viewBox='0 0 24 24'><g fill='none' stroke='" + color
            + "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>" + shape + "</g></svg>";
        QPixmap pixmap;
        if (pixmap.loadFromData(svg, "SVG")) result.addPixmap(pixmap);
    }
    return result;
}

} // namespace stellar::ui
