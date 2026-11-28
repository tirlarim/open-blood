// The svg image provider draws the icons with the Qt SVG library alone, without the SVG
// image plugin, which the test images leave out.

#include "SvgImageProvider.h"
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ob::gui;

class SvgImageProviderTest : public QObject {
  Q_OBJECT

private slots:
  void drawsMarkupAtTheRequestedSize() {
    // The markup that Theme.svgSource puts in the URL, in base64url.
    const auto svg = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">)svg"
                     R"svg(<rect x="0" y="0" width="12" height="24" fill="rgb(255,0,19)"/></svg>)svg"_ba;
    SvgImageProvider provider;
    QSize size;
    const auto image = provider.requestImage(u"data/"_s + QString::fromLatin1(svg.toBase64(QByteArray::Base64UrlEncoding)),
                                             &size, {48, 48});
    QCOMPARE(image.size(), QSize(48, 48));
    QCOMPARE(size, QSize(48, 48));
    QCOMPARE(image.pixelColor(10, 24), QColor(255, 0, 19));
    QCOMPARE(image.pixelColor(38, 24).alpha(), 0);
  }

  void keepsTheAspectRatioOfOneRequestedSide() {
    const auto svg = R"(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10"/>)"_ba;
    QCOMPARE(renderSvg(svg, {40, 0}).size(), QSize(40, 20));
    QCOMPARE(renderSvg(svg, {}).size(), QSize(20, 10));
  }

  void returnsNoImageForBadInput() {
    SvgImageProvider provider;
    QVERIFY(provider.requestImage(u"data/bm90IHN2Zw"_s, nullptr, {16, 16}).isNull());
    QVERIFY(provider.requestImage(u"resource/missing.svg"_s, nullptr, {16, 16}).isNull());
    QVERIFY(provider.requestImage(u"other"_s, nullptr, {16, 16}).isNull());
  }
};

QTEST_GUILESS_MAIN(SvgImageProviderTest)
#include "SvgImageProviderTest.moc"
