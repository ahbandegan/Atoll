#include "atena/AtenaController.h"
#include "atena/core/AttachmentManager.h"
#include "atena/core/MarkdownParser.h"
#include "atena/core/StreamParser.h"
#include "atena/core/TextDirectionHelper.h"
#include "atena/data/DatabaseManager.h"
#include "atena/models/MessageListModel.h"

#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace atena;

class AtenaTests : public QObject {
    Q_OBJECT

private slots:
    void testTextDirectionDetection();
    void testStreamParserNativeAndThinkTags();
    void testMarkdownParserBiDiAndCodeHighlight();
    void testAttachmentManagerTextAndImage();
    void testDatabaseAndMessageStreaming();
    void testControllerInitAndDraft();
};

void AtenaTests::testTextDirectionDetection()
{
    QVERIFY(TextDirectionHelper::detectRtl(QStringLiteral("سلام دنیا")));
    QVERIFY(TextDirectionHelper::detectRtl(QStringLiteral("### عنوان فارسی")));
    QVERIFY(TextDirectionHelper::detectRtl(QStringLiteral("1. مورد اول فارسی")));
    QVERIFY(TextDirectionHelper::detectRtl(QStringLiteral("**توضیح** درباره `std::vector`")));
    QVERIFY(!TextDirectionHelper::detectRtl(QStringLiteral("Hello world")));
    QVERIFY(!TextDirectionHelper::detectRtl(QStringLiteral("`int x = 5;` سلام")));
    QVERIFY(!TextDirectionHelper::detectRtl(QStringLiteral("   ")));

    TextDirectionHelper helper;
    QCOMPARE(helper.layoutDirection(QStringLiteral("سلام")), static_cast<int>(Qt::RightToLeft));
    QCOMPARE(helper.layoutDirection(QStringLiteral("Hello")), static_cast<int>(Qt::LeftToRight));
}

void AtenaTests::testStreamParserNativeAndThinkTags()
{
    StreamParser parser;

    const QByteArray part1 = "{\"message\":{\"role\":\"assistant\",\"content\":\"<thi";
    const QByteArray part2 = "nk>فکر اول</th\"}}\n";
    const QByteArray part3 = "{\"message\":{\"role\":\"assistant\",\"content\":\"ink>\\n\\nپاسخ نهایی\"},\"done\":false}\n";
    const QByteArray part4 = "{\"message\":{\"role\":\"assistant\",\"thinking\":\"extra thought\",\"content\":\"!\"},\"done\":true,\"eval_count\":42}\n";

    QString accContent;
    QString accThinking;
    bool sawDone = false;

    auto consume = [&](const QVector<StreamEvent> &evs) {
        for (const auto &ev : evs) {
            accContent += ev.contentDelta;
            accThinking += ev.thinkingDelta;
            if (ev.done) {
                sawDone = true;
            }
        }
    };

    consume(parser.feed(part1));
    QVERIFY(accContent.isEmpty());
    consume(parser.feed(part2));
    consume(parser.feed(part3));
    consume(parser.feed(part4));
    consume(parser.flush());

    QCOMPARE(accThinking, QStringLiteral("فکر اولextra thought"));
    QCOMPARE(accContent, QStringLiteral("پاسخ نهایی!"));
    QVERIFY(sawDone);
}

void AtenaTests::testMarkdownParserBiDiAndCodeHighlight()
{
    const QString md = QStringLiteral(
        "# سلام دنیا\n\n"
        "این یک متن فارسی با کد خطی `std::vector<int>` است.\n\n"
        "```cpp\n"
        "// comment\n"
        "int main() {\n"
        "    return 42;\n"
        "}\n"
        "```\n\n"
        "English paragraph with **bold** and *italic*.\n\n"
        "- مورد اول\n"
        "- Second item\n");

    const QVariantList blocks = MarkdownParser::parseBlocks(md);
    QCOMPARE(blocks.size(), 5);

    QCOMPARE(blocks[0].toMap().value("type").toString(), QStringLiteral("heading"));
    QCOMPARE(blocks[0].toMap().value("isRtl").toBool(), true);

    QCOMPARE(blocks[1].toMap().value("type").toString(), QStringLiteral("paragraph"));
    QCOMPARE(blocks[1].toMap().value("isRtl").toBool(), true);
    QVERIFY(blocks[1].toMap().value("html").toString().contains(QChar(0x2066)));
    QVERIFY(blocks[1].toMap().value("html").toString().contains(QStringLiteral("JetBrains Mono")));

    const QVariantMap codeBlock = blocks[2].toMap();
    QCOMPARE(codeBlock.value("type").toString(), QStringLiteral("code"));
    QCOMPARE(codeBlock.value("language").toString(), QStringLiteral("cpp"));
    QCOMPARE(codeBlock.value("isRtl").toBool(), false);
    QVERIFY(codeBlock.value("highlightedHtml").toString().contains(QStringLiteral("#cba6f7")));
    QVERIFY(codeBlock.value("highlightedHtml").toString().contains(QStringLiteral("#fab387")));
    QVERIFY(codeBlock.value("highlightedHtml").toString().contains(QStringLiteral("#6c7086")));

    QCOMPARE(blocks[3].toMap().value("type").toString(), QStringLiteral("paragraph"));
    QCOMPARE(blocks[3].toMap().value("isRtl").toBool(), false);
    QVERIFY(blocks[3].toMap().value("html").toString().contains(QStringLiteral("<b>bold</b>")));

    const QVariantList listItems = blocks[4].toMap().value("items").toList();
    QCOMPARE(listItems.size(), 2);
    QCOMPARE(listItems[0].toMap().value("isRtl").toBool(), true);
    QCOMPARE(listItems[1].toMap().value("isRtl").toBool(), false);
}

void AtenaTests::testAttachmentManagerTextAndImage()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    const QString cppPath = tempDir.filePath(QStringLiteral("sample.cpp"));
    {
        QFile f(cppPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("int add(int a, int b) { return a + b; }\n");
    }

    const QString imgPath = tempDir.filePath(QStringLiteral("pixel.png"));
    {
        QImage img(4, 4, QImage::Format_RGB32);
        img.fill(Qt::blue);
        QVERIFY(img.save(imgPath, "PNG"));
    }

    AttachmentManager mgr;
    QVERIFY(mgr.addFilePath(cppPath));
    QVERIFY(mgr.addFilePath(imgPath));
    QCOMPARE(mgr.count(), 2);

    const QString composed =
        AttachmentManager::composePromptWithAttachments(QStringLiteral("Review this"), mgr.items());
    QVERIFY(composed.contains(QStringLiteral("### Attached File: `sample.cpp`")));
    QVERIFY(composed.contains(QStringLiteral("```cpp")));
    QVERIFY(composed.contains(QStringLiteral("Review this")));

    const QStringList images = AttachmentManager::extractImageBase64List(mgr.items());
    QCOMPARE(images.size(), 1);
    QVERIFY(!images.first().isEmpty());

    const QString json = AttachmentManager::serializeToJson(mgr.items());
    const auto restored = AttachmentManager::deserializeFromJson(json);
    QCOMPARE(restored.size(), 2);
    QCOMPARE(restored[0].fileName, QStringLiteral("sample.cpp"));
    QCOMPARE(restored[1].kind, QStringLiteral("image"));
}

void AtenaTests::testDatabaseAndMessageStreaming()
{
    DatabaseManager db;
    QVERIFY(db.initialize(QStringLiteral(":memory:")));

    ConversationRecord conv;
    conv.id = QStringLiteral("conv-1");
    conv.title = QStringLiteral("گفتگوی تستی");
    conv.model = QStringLiteral("qwen3:8b");
    conv.createdAt = 1000;
    conv.updatedAt = 2000;
    QVERIFY(db.createConversation(conv));

    MessageRecord m1;
    m1.id = QStringLiteral("msg-1");
    m1.conversationId = conv.id;
    m1.role = QStringLiteral("user");
    m1.content = QStringLiteral("سلام");
    m1.createdAt = 1001;
    m1.seq = 1;
    QVERIFY(db.insertMessage(m1));

    const auto loadedConvs = db.loadConversations(QStringLiteral("تستی"));
    QCOMPARE(loadedConvs.size(), 1);
    QCOMPARE(loadedConvs.first().id, conv.id);

    MessageListModel model;
    model.appendMessage(m1, false);

    MessageRecord m2;
    m2.id = QStringLiteral("msg-2");
    m2.conversationId = conv.id;
    m2.role = QStringLiteral("assistant");
    m2.seq = 2;
    model.appendMessage(m2, true);

    QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
    QSignalSpy dataChangedSpy(&model, &QAbstractItemModel::dataChanged);

    model.appendStreamingDelta(QString(), QStringLiteral("Thinking..."), 150, true);
    model.appendStreamingDelta(QStringLiteral("Hello "), QString(), 220, false);
    model.appendStreamingDelta(QStringLiteral("world!"), QString(), 220, false);
    model.finishStreaming();

    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(dataChangedSpy.count() >= 4);
    QCOMPARE(model.data(model.index(1), MessageListModel::ContentRole).toString(),
             QStringLiteral("Hello world!"));
    QCOMPARE(model.data(model.index(1), MessageListModel::ThinkingRole).toString(),
             QStringLiteral("Thinking..."));
    QCOMPARE(model.data(model.index(1), MessageListModel::IsStreamingRole).toBool(), false);

    QVERIFY(db.setSetting(QStringLiteral("ollama_url"), QStringLiteral("http://localhost:11434")));
    QCOMPARE(db.getSetting(QStringLiteral("ollama_url")), QStringLiteral("http://localhost:11434"));
}

void AtenaTests::testControllerInitAndDraft()
{
    AtenaController ctrl;
    QVERIFY(ctrl.initialize(QStringLiteral(":memory:"), false));
    ctrl.setDraftText(QStringLiteral("سلام آتنا"));
    QCOMPARE(ctrl.draftText(), QStringLiteral("سلام آتنا"));
}

QTEST_MAIN(AtenaTests)
#include "test_atena.moc"
