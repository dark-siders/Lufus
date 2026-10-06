#pragma once

#include "core/windows/RegistryHive.h"
#include "core/windows/UnattendOptions.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WindowsUnattend.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <vector>

namespace lufsus {

/// Описание одного преобразования, которое нужно применить к ISO
struct TransformAction
{
    enum class Type
    {
        InjectFile,      // вставить файл по пути (содержимое в QByteArray)
        ReplaceFile,     // заменить файл по пути (содержимое в QByteArray)
        DeleteFile,      // удалить файл по пути
        RenameFile,      // переименовать файл (старый путь -> новый путь)
        InjectUnattend,  // инъекция autounattend.xml (содержимое уже собрано)
        PatchRegistry,   // офлайн-правка hive внутри WIM (RegistryHive::RegistryDword)
    };

    Type type = Type::InjectFile;
    QString targetPath;      // путь внутри ISO (например, "sources/autounattend.xml")
    QByteArray content;      // содержимое для Inject/Replace/InjectUnattend
    QString newName;         // для RenameFile

    /// Для Type::PatchRegistry: путь к WIM и hive, ключ и значения.
    /// Сам hive правит привилегированный воркер, план только описывает намерение.
    QString wimPath;         // например, "sources/boot.wim"
    QString hivePath;        // путь к SYSTEM внутри WIM
    QString hivePrefix;      // виртуальный корень для reged
    QString hiveKeyPath;     // ключ внутри hive
    QList<RegistryDword> values;

    // Для InjectUnattend: куда класть — true = в boot.wim (Autounattend.xml в корне),
    // false = на носитель как sources/$OEM$/$$/Panther/unattend.xml
    bool injectIntoBootWim = false;
};

/// План преобразований для конкретного ISO
struct TransformPlan
{
    QList<TransformAction> actions;
    qint64 estimatedSizeIncrease = 0;  // прирост размера в байтах
    QStringList warnings;              // некритичные предупреждения
};

/// Оркестратор Windows-модификаций
///
/// Определяет, какие преобразования нужны на основе UnattendOptions и WindowsImageInfo,
/// рассчитывает резерв места и выдаёт план действий для ISO-конвейера.
class WindowsCustomizer
{
public:
    /// Входные параметры для построения плана
    struct Input
    {
        UnattendOptions unattendOpts;
        WindowsImageInfo imageInfo;
        qint64 isoSize = 0;           // размер исходного ISO
        qint64 targetMediaSize = 0;   // размер целевого носителя (0 = не проверять)
    };

    /// Строит план преобразований
    /// Возвращает пустой план при ошибке (error заполняется)
    static TransformPlan buildPlan(const Input& input, QString* error = nullptr);

public:
    static qint64 estimateActionSize(const TransformAction& action);

    /// Сколько примерно добавят к образу преобразования плана.
    ///
    /// Это оценка прироста, а не размер раздела: запас под ФС, раскладку разделов
    /// и «подушку» посчитает IsoLayoutPlanner по этому числу. Удаление файлов
    /// место не высвобождает для нас — при расчёте берётся максимум с нулём.
    static quint64 reserveBytesFor(const QList<TransformAction>& actions);

    /// Есть ли в плане действия, которые выполняются правкой WIM
    /// (офлайн-правка SYSTEM, autounattend.xml внутри boot.wim).
    /// Для них обязательны wimlib-imagex и reged.
    static bool needsWimTools(const QList<TransformAction>& actions);

private:
    static void addLabConfigActions(TransformPlan& plan);
    static void addAppraiserActions(TransformPlan& plan);
    static void addUnattendInjectionActions(TransformPlan& plan, const UnattendOptions& opts,
                                            const WindowsImageInfo& info);
};

} // namespace lufsus