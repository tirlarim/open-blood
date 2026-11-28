#pragma once

// Draws the app's SVG images with the Qt SVG library, so they need no SVG image or icon
// plugin at run time; distributions ship those plugins in packages of their own.

#include <QByteArray>
#include <QIcon>
#include <QImage>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>

namespace ob::gui {

// Draws svg at size; a size of zero in one dimension keeps the aspect ratio of the
// other, and an invalid size uses the size that the SVG declares. Returns a null image
// when svg is not valid SVG.
QImage renderSvg(const QByteArray& svg, QSize size);

// The window icon, drawn from the SVG resource at path.
QIcon svgIcon(const QString& path);

// Serves image://svg/data/<markup in base64url> and image://svg/resource/<path in qrc:/>.
class SvgImageProvider final : public QQuickImageProvider {
public:
  SvgImageProvider();

  QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};

}  // namespace ob::gui
