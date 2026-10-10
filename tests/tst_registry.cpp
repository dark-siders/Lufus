#include <QtTest>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <vector>
#include <cstdint>
#include <cstring>

#include "core/windows/RegistryHive.h"

using namespace lufsus;

namespace {

//--- Порт mkhive.py: генератор валидного REGF hive -----------------------------
// Работает с reged (проверено на Python-версии). Использует std::vector<uint8_t>
// во избежание проблем с QByteArray на стеке.

using ByteArray = std::vector<uint8_t>;

constexpr uint32_t BS = 0x1000;
constexpr uint32_t NONE = 0xFFFFFFFFu;
constexpr uint16_t KEY_ROOT = 0x2C;
constexpr uint16_t KEY_NORMAL = 0x20;

uint32_t readU32(const ByteArray& data, size_t at) {
    return uint32_t(data[at]) | uint32_t(data[at+1]) << 8 |
           uint32_t(data[at+2]) << 16 | uint32_t(data[at+3]) << 24;
}

// Для предвыделенных буферов (hbin, base block) - пишем по смещению
void writeU32_at(ByteArray& data, size_t at, uint32_t value) {
    if (at + 3 >= data.size()) {
        fprintf(stderr, "writeU32_at OOB: at=%zu, size=%zu\n", at, data.size());
        return;
    }
    data[at]   = uint8_t(value & 0xFF);
    data[at+1] = uint8_t((value >> 8) & 0xFF);
    data[at+2] = uint8_t((value >> 16) & 0xFF);
    data[at+3] = uint8_t((value >> 24) & 0xFF);
}

void writeU16_at(ByteArray& data, size_t at, uint16_t value) {
    if (at + 1 >= data.size()) {
        fprintf(stderr, "writeU16_at OOB: at=%zu, size=%zu\n", at, data.size());
        return;
    }
    data[at]   = uint8_t(value & 0xFF);
    data[at+1] = uint8_t((value >> 8) & 0xFF);
}

// Для динамических записей (nkRecord, vkRecord) - добавляем в конец
void appendU32(ByteArray& data, uint32_t value) {
    data.push_back(uint8_t(value & 0xFF));
    data.push_back(uint8_t((value >> 8) & 0xFF));
    data.push_back(uint8_t((value >> 16) & 0xFF));
    data.push_back(uint8_t((value >> 24) & 0xFF));
}

void appendU16(ByteArray& data, uint16_t value) {
    data.push_back(uint8_t(value & 0xFF));
    data.push_back(uint8_t((value >> 8) & 0xFF));
}

uint16_t readU16(const ByteArray& data, size_t at) {
    return uint16_t(data[at]) | uint16_t(data[at+1]) << 8;
}

int align8(int size) { return (size + 7) & ~7; }


class HiveBuilder {
public:
    HiveBuilder() : hbin(BS), cursor(0x20) {
        hbin[0] = 'h'; hbin[1] = 'b'; hbin[2] = 'i'; hbin[3] = 'n';
        writeU32_at(hbin, 0x04, 0);
        writeU32_at(hbin, 0x08, BS);
    }

    int reserve(size_t payloadSize)
    {
        int off = cursor;
        int size = align8(int(4 + payloadSize));
        if (off + 3 >= (int)hbin.size()) {
            fprintf(stderr, "reserve OOB: off=%d, hbin.size()=%zu\n", (int)off, hbin.size());
            return 0;
        }
        writeU32_at(hbin, off, 0u - uint32_t(size));
        cursor += size;
        if (cursor > hbin.size()) {
            fprintf(stderr, "reserve cursor overflow: cursor=%zu, hbin.size()=%zu\n", cursor, hbin.size());
        }
        return off;
    }

    int ref(int off) const { return off; }

    void write(int off, const ByteArray& payload)
    {
        if (off + 4 + (int)payload.size() > (int)hbin.size()) {
            fprintf(stderr, "write OOB: off=%d, payloadSize=%zu, hbin.size()=%zu\n", off, payload.size(), hbin.size());
            return;
        }
        std::copy(payload.begin(), payload.end(), hbin.begin() + off + 4);
    }

    int put(const ByteArray& payload) {
        int off = reserve(payload.size());
        write(off, payload);
        return off;
    }

    void finish() {
        size_t free = BS - cursor;
        if (free >= 8) writeU32_at(hbin, cursor, uint32_t(free));
    }

    ByteArray block() const { return hbin; }

private:
    ByteArray hbin;
    size_t cursor;
};

ByteArray nkRecord(const ByteArray& name, uint32_t parent, uint32_t subkeyList,
                   int numSubkeys, int numValues, uint32_t valueList,
                   uint16_t type = KEY_NORMAL) {
    ByteArray r;
    r.push_back('n'); r.push_back('k');
    appendU16(r, type);
    r.insert(r.end(), 8, 0);
    appendU32(r, 0);
    appendU32(r, parent);
    appendU32(r, uint32_t(numSubkeys));
    r.insert(r.end(), 4, 0);
    appendU32(r, subkeyList);
    r.insert(r.end(), 4, 0);
    appendU32(r, uint32_t(numValues));
    appendU32(r, valueList);
    for (int i = 0; i < 4; ++i) { appendU32(r, NONE); }
    appendU32(r, uint32_t(name.size()));
    r.insert(r.end(), 4, 0);
    appendU16(r, uint16_t(name.size()));
    appendU16(r, 0);
    r.insert(r.end(), name.begin(), name.end());
    return r;
}

ByteArray vkRecord(const ByteArray& name, uint32_t value) {
    ByteArray r;
    r.push_back('v'); r.push_back('k');
    appendU16(r, uint16_t(name.size()));
    appendU32(r, 4u | 0x80000000u);
    appendU32(r, value);
    appendU32(r, 4);
    appendU16(r, 1);
    appendU16(r, 0);
    r.insert(r.end(), name.begin(), name.end());
    return r;
}

ByteArray valueList(const std::vector<int>& refs) {
    ByteArray r;
    for (int ref : refs) appendU32(r, uint32_t(ref));
    return r;
}

uint32_t nameHash(const ByteArray& name)
{
    uint32_t h = 0;
    for (uint8_t ch : name) {
        h = ((h << 1) | (h >> 31)) & 0xFFFFFFFFu;
        h &= 0xFFFFFFFEu;
        h = (h + ch) & 0xFFFFFFFFu;
    }
    return h;
}

ByteArray lhIndex(const std::vector<std::pair<uint32_t, int>>& entries) {
    ByteArray r; r.push_back('l'); r.push_back('h');
    appendU16(r, uint16_t(entries.size()));
    for (auto& e : entries) {
        appendU32(r, uint32_t(e.second));
        appendU32(r, e.first);
    }
    return r;
}


ByteArray baseBlock(int rootRef) {
    ByteArray b(BS, 0);
    b[0]='r'; b[1]='e'; b[2]='g'; b[3]='f';
    writeU32_at(b, 0x04, 1); writeU32_at(b, 0x08, 1); writeU32_at(b, 0x0C, 0);
    writeU16_at(b, 0x14, 1); writeU16_at(b, 0x18, 3); writeU32_at(b, 0x1C, 0);
    writeU32_at(b, 0x20, 1); writeU32_at(b, 0x24, uint32_t(rootRef));
    writeU32_at(b, 0x28, 1); writeU32_at(b, 0x2C, 1);
    uint32_t ck = 0;
    for (size_t i = 0; i < 0x1FC; i += 4) ck ^= readU32(b, i);
    writeU32_at(b, 0x1FC, ck);
    return b;
}

// Строка в ByteArray
ByteArray BA(const char* s) {
    return ByteArray(s, s + std::strlen(s));
}

// Сборка hive: root -> Setup -> [LabConfig с 3 DWORD]
QByteArray buildHive(bool withLabConfig) {
    HiveBuilder b;

    int rootOff = b.reserve(nkRecord(BA("root"), NONE, NONE, 1, 0, NONE, KEY_ROOT).size());
    int rootRef = b.ref(rootOff);

    int setupOff = b.reserve(nkRecord(BA("Setup"), rootRef, NONE, 0, 0, NONE).size());
    int setupRef = b.ref(setupOff);

    std::vector<std::pair<uint32_t, int>> setupChildren;
    if (withLabConfig) {
        std::vector<int> vrefs;
        for (const char* name : {"BypassTPMCheck", "BypassSecureBootCheck", "BypassRAMCheck"}) {
            vrefs.push_back(b.ref(b.put(vkRecord(BA(name), 1))));
        }
        int listRef = b.ref(b.put(valueList(vrefs)));
        int labOff = b.put(nkRecord(BA("LabConfig"), setupRef, NONE, 0, 3, listRef));
        setupChildren.emplace_back(nameHash(BA("LabConfig")), b.ref(labOff));
    }

    uint32_t setupList = NONE;
    if (!setupChildren.empty()) {
        setupList = uint32_t(b.ref(b.put(lhIndex(setupChildren))));
    }
    b.write(setupOff, nkRecord(BA("Setup"), rootRef, setupList, int(setupChildren.size()), 0, NONE));

    uint32_t rootList = uint32_t(b.ref(b.put(lhIndex({{nameHash(BA("Setup")), setupRef}}))));
    b.write(rootOff, nkRecord(BA("root"), rootRef, rootList, 1, 0, NONE, KEY_ROOT));

    b.finish();
    ByteArray result = baseBlock(rootRef);
    ByteArray hbin = b.block();
    result.insert(result.end(), hbin.begin(), hbin.end());
    return QByteArray(reinterpret_cast<const char*>(result.data()), result.size());
}

} // anonymous namespace

class TestRegistry : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase() {}

  //--- Чистая логика формата .reg (без reged) ---

  void hardwareBypassMatchesRufus()
  {
    const QStringList names = RegistryHive::hardwareBypassNames();
    QCOMPARE(names.size(), 5);
    QVERIFY(names.contains(QStringLiteral("BypassTPMCheck")));
    QVERIFY(names.contains(QStringLiteral("BypassSecureBootCheck")));
    QVERIFY(names.contains(QStringLiteral("BypassRAMCheck")));
    QVERIFY(names.contains(QStringLiteral("BypassCPUCheck")));
    QVERIFY(names.contains(QStringLiteral("BypassStorageCheck")));
  }

  void buildsImportReg()
  {
    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }
    const QByteArray reg = RegistryHive::buildImportReg(
        RegistryHive::defaultPrefix(), RegistryHive::labConfigPath(), values);

    QVERIFY(reg.startsWith("Windows Registry Editor Version 5.00\r\n"));
    QVERIFY(reg.contains("[HKEY_LOCAL_MACHINE\\Setup\\LabConfig]\r\n"));
    QVERIFY(reg.contains("\"BypassTPMCheck\"=dword:00000001\r\n"));
    QVERIFY(reg.contains("\"BypassSecureBootCheck\"=dword:00000001\r\n"));
    QVERIFY(reg.contains("\"BypassRAMCheck\"=dword:00000001\r\n"));
    QVERIFY(reg.contains("\"BypassCPUCheck\"=dword:00000001\r\n"));
    QVERIFY(reg.contains("\"BypassStorageCheck\"=dword:00000001\r\n"));
    QCOMPARE(RegistryHive::parseDwords(reg, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(),
                                       RegistryHive::hardwareBypassNames())
                 .size(),
             5);
  }

  void regValuesAreZeroPadded()
  {
    const QByteArray reg = RegistryHive::buildImportReg(
        QStringLiteral("HKEY_LOCAL_MACHINE"), QStringLiteral("\\Setup\\LabConfig"),
        {{QStringLiteral("Flag"), quint32(0x0B)}});
    QVERIFY2(reg.contains("\"Flag\"=dword:0000000b"),
             reg.constData());
  }

  void parsesOnlyRequestedSection()
  {
    QByteArray reg("Windows Registry Editor Version 5.00\r\n"
                   "\r\n"
                   "[HKEY_LOCAL_MACHINE\\Setup]\r\n"
                   "\"Unrelated\"=dword:00000007\r\n"
                   "\r\n"
                   "[HKEY_LOCAL_MACHINE\\Setup\\LabConfig]\r\n"
                   "\"BypassTPMCheck\"=dword:00000001\r\n"
                   "\"BypassRAMCheck\"=dword:00000001\r\n"
                   "\r\n"
                   "[HKEY_LOCAL_MACHINE\\Setup\\LabConfig\\Nested]\r\n"
                   "\"BypassTPMCheck\"=dword:00000009\r\n");

    QCOMPARE(RegistryHive::parseDwords(reg, QStringLiteral("HKEY_LOCAL_MACHINE"),
                                       QStringLiteral("\\Setup\\LabConfig"),
                                       {QStringLiteral("BypassTPMCheck"), QStringLiteral("BypassRAMCheck")}),
             (QList<quint32>{1, 1}));
    QCOMPARE(RegistryHive::parseDwords(reg, QStringLiteral("HKEY_LOCAL_MACHINE"),
                                       QStringLiteral("\\Setup\\LabConfig\\Nested"),
                                       {QStringLiteral("BypassTPMCheck")}),
             (QList<quint32>{9}));
  }

  void parsesMissingValuesAsAbsent()
  {
    const QByteArray reg("[HKEY_LOCAL_MACHINE\\Setup\\LabConfig]\r\n"
                         "\"BypassTPMCheck\"=dword:00000001\r\n");
    const QList<quint32> found =
        RegistryHive::parseDwords(reg, QStringLiteral("HKEY_LOCAL_MACHINE"),
                                  QStringLiteral("\\Setup\\LabConfig"), RegistryHive::hardwareBypassNames());
    QCOMPARE(found.size(), 1);
  }

  void rejectsUnsafeKeySpec()
  {
    QString error;
    QVERIFY(RegistryHive::isSafeKeySpec(QStringLiteral("HKEY_LOCAL_MACHINE"),
                                        QStringLiteral("\\Setup\\LabConfig"), &error));
    QVERIFY(!RegistryHive::isSafeKeySpec(QStringLiteral("HKLM"), QStringLiteral("\\Setup\n[ Evil]"), &error));
    QVERIFY(!RegistryHive::isSafeKeySpec(QStringLiteral("HKLM"), QStringLiteral("\\Setup\r"), &error));
    QVERIFY(!RegistryHive::isSafeKeySpec(QStringLiteral("HKLM"), QStringLiteral("\\Set[up]"), &error));
    QVERIFY(!RegistryHive::isSafeKeySpec(QStringLiteral("HKLM"), QStringLiteral("\\Se\"tup"), &error));
    QVERIFY(!RegistryHive::isSafeKeySpec(QString(), QStringLiteral("\\Setup"), &error));
    QVERIFY(!error.isEmpty());
  }

  void rejectsMissingHive()
  {
    QString error;
    QVERIFY(!RegistryHive::writeDwords("/nonexistent.dat",
                                       RegistryHive::defaultPrefix(), RegistryHive::labConfigPath(),
                                       {}, {}, nullptr));
  }

  void rejectsEmptyValueList()
  {
    QString error;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile empty(dir.filePath("empty.dat"));
    QVERIFY(empty.open(QIODevice::WriteOnly));
    empty.close();
    QVERIFY(!RegistryHive::writeDwords(empty.fileName(),
                                       RegistryHive::defaultPrefix(), RegistryHive::labConfigPath(),
                                       {}, {}, nullptr));
  }

  //--- Часть, требующая reged: настоящий круг импорт → экспорт ---

  void importsIntoHiveWithoutKey()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Валидный hive БЕЗ ключа LabConfig
    const QString hive = dir.filePath("no-key.dat");
    QFile f(hive);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(buildHive(false)); // без LabConfig
    f.close();

    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }

    QString error;
    QVERIFY2(RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values, {}, &error),
             qPrintable(error));
    QVERIFY(error.isEmpty());

    QVERIFY2(RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                        RegistryHive::labConfigPath(),
                                        RegistryHive::hardwareBypassNames(), 1, {}, &error),
             qPrintable(error));
  }

  void importIsIdempotent()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString hive = dir.filePath("with-key.dat");
    QFile f(hive);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(buildHive(true)); // С LabConfig
    f.close();

    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }

    QString error;
    QVERIFY2(RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values, {}, &error),
             qPrintable(error));
    QVERIFY2(RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values, {}, &error),
             qPrintable(error));
  }

  void verifiesExistingValues()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString hive = dir.filePath("verify.dat");
    QFile f(hive);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(buildHive(true)); // С LabConfig
    f.close();

    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }
    RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                              RegistryHive::labConfigPath(), values, {}, nullptr);

    QString error;
    QVERIFY(RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(),
                                       RegistryHive::hardwareBypassNames(), 1, {}, &error));

    QVERIFY(!RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                        RegistryHive::labConfigPath(),
                                        RegistryHive::hardwareBypassNames(), 0, {}, &error));
    QVERIFY(!error.isEmpty());
  }

  void detectsMissingKeyOnVerify()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    const QString hive = "/nonexistent.dat";
    QString error;
    QVERIFY(!RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                         QStringLiteral("\\Setup\\LabConfig"),
                                         RegistryHive::hardwareBypassNames(), 1, {}, &error));
    QVERIFY(!error.isEmpty());
  }

  void honoursCancellation()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString hive = dir.filePath("cancel.dat");
    QFile f(hive);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(buildHive(true)); // С LabConfig
    f.close();

    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }

    QString error;
    QVERIFY(!RegistryHive::writeDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values,
                                       [] { return true; }, &error));
    QVERIFY(!error.isEmpty());
  }

  //--- Настоящий SYSTEM hive из boot.wim реального Windows ISO ---
  // Фикстура в git не коммитится: путь задаётся переменной окружения
  // LUFUS_TEST_SYSTEM_HIVE, без неё (или без файла) тест пропускается —
  // CI и чужие машины не падают. Исходник копируется во временный
  // каталог и никогда не правится.

  void roundTripOnRealSystemHive()
  {
    if (!RegistryHive::isAvailable()) {
      QSKIP(qPrintable(RegistryHive::missingReason()));
    }

    const QString fixture = QString::fromLocal8Bit(qgetenv("LUFUS_TEST_SYSTEM_HIVE"));
    if (fixture.isEmpty()) {
      QSKIP("LUFUS_TEST_SYSTEM_HIVE is not set");
    }
    if (!QFile::exists(fixture)) {
      QSKIP(qPrintable(QStringLiteral("fixture not found: %1").arg(fixture)));
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString hive = dir.filePath("SYSTEM");
    QVERIFY2(QFile::copy(fixture, hive), qPrintable(hive));

    QList<RegistryDword> values;
    for (const QString &name : RegistryHive::hardwareBypassNames()) {
      values.append({name, 1});
    }

    QString error;
    // LabConfig в свежем hive обычно отсутствует — reged должен создать
    // ключ и записать значения поверх настоящей структуры реестра
    QVERIFY2(RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values, {}, &error),
             qPrintable(error));
    QVERIFY2(RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                        RegistryHive::labConfigPath(),
                                        RegistryHive::hardwareBypassNames(), 1, {}, &error),
             qPrintable(error));

    // Обратный экспорт нашёл значения — значит, они действительно в hive,
    // а не только в выводе утилиты: ожидание 0 должно провалиться
    QVERIFY(!RegistryHive::verifyDwords(hive, RegistryHive::defaultPrefix(),
                                        RegistryHive::labConfigPath(),
                                        RegistryHive::hardwareBypassNames(), 0, {}, &error));

    // Повторный импорт поверх настоящего hive — идемпотентен
    QVERIFY2(RegistryHive::applyDwords(hive, RegistryHive::defaultPrefix(),
                                       RegistryHive::labConfigPath(), values, {}, &error),
             qPrintable(error));
  }
};

QTEST_MAIN(TestRegistry)
#include "tst_registry.moc"