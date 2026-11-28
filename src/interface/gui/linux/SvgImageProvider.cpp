#include "SvgImageProvider.h"
#include <QFile>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

using namespace Qt::StringLiterals;

namespace ob::gui {
namespace {

QByteArray resource(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QSize targetSize(const QSize declared, const QSize requested) {
  if (requested.width() > 0 && requested.height() > 0) {
    return requested;
  }
  if (requested.width() > 0 && declared.width() > 0) {
    return {requested.width(), requested.width() * declared.height() / declared.width()};
  }
  if (requested.height() > 0 && declared.height() > 0) {
    return {requested.height() * declared.width() / declared.height(), requested.height()};
  }
  return declared;
}

}  // namespace

QImage renderSvg(const QByteArray& svg, const QSize size) {
  QSvgRenderer renderer(svg);
  const auto target = targetSize(renderer.defaultSize(), size);
  if (!renderer.isValid() || target.isEmpty()) {
    return {};
  }
  QImage image(target, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  QPainter painter(&image);
  renderer.render(&painter);
  return image;
}

QIcon svgIcon(const QString& path) {
  const auto svg = resource(path);
  QIcon icon;
  for (const int side : {16, 24, 32, 48, 64, 128, 256, 512}) {
    if (const auto image = renderSvg(svg, {side, side}); !image.isNull()) {
      icon.addPixmap(QPixmap::fromImage(image));
    }
  }
  return icon;
}

SvgImageProvider::SvgImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage SvgImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
  QByteArray svg;
  if (id.startsWith(u"data/"_s)) {
    svg = QByteArray::fromBase64(id.sliced(5).toLatin1(), QByteArray::Base64UrlEncoding);
  } else if (id.startsWith(u"resource/"_s)) {
    svg = resource(u":/"_s + id.sliced(9));
  }
  auto image = renderSvg(svg, requestedSize);
  if (size) {
    *size = image.size();
  }
  return image;
}

}  // namespace ob::gui
