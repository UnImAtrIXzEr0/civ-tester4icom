#include "core/about.h"

#include <QFile>
#include <QtTest>

class TestAbout : public QObject
{
    Q_OBJECT

private slots:
    void versionMatchesBuild()
    {
        QCOMPARE(civ::programVersion(), QStringLiteral(EXPECTED_VERSION));
    }

    void copyrightMatchesLicence()
    {
        QVERIFY(readFile("LICENSE").contains(civ::copyrightNotice()));
    }

    // Program, README and both specifications must carry the identical notice.
    void noticeIsIdenticalEverywhere_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("README") << "README.md";
        QTest::newRow("specification EN") << "docs/SPECIFICATION.md";
        QTest::newRow("specification DE") << "docs/SPEZIFIKATION.md";
    }

    void noticeIsIdenticalEverywhere()
    {
        QFETCH(QString, file);
        const QString text = readFile(file);
        QVERIFY(text.contains(civ::independenceNotice(civ::Language::English)));
        QVERIFY(text.contains(civ::independenceNotice(civ::Language::German)));
    }

private:
    static QString readFile(const QString &relativePath)
    {
        QFile file(QStringLiteral(SOURCE_DIR "/") + relativePath);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(file.readAll());
    }
};

QTEST_APPLESS_MAIN(TestAbout)
#include "tst_about.moc"
