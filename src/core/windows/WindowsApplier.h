//--- Выполнение Windows-модификаций, которые нельзя сделать распаковкой образа ---
#pragma once

#include "core/windows/WindowsCustomizer.h"

#include <QString>
#include <QStringList>

#include <functional>

namespace lufsus {

/// Правка boot.wim на месте: офлайн-реестр SYSTEM и Autounattend.xml внутри образа.
///
/// Файловые преобразования (appraiserres, unattend на носитель) делает распаковка
/// IsoExtractor. Сюда попадает только то, что лежит внутри WIM: содержимое
/// install.wim не трогаем — Rufus открывает его только на чтение, и мы так же.
///
/// Выполняет привилегированный воркер на примонтированном разделе: Hive и
/// содержимое unattend извлекаются во временный каталог и возвращаются в образ
/// командой `wimlib-imagex update`, которая дописывает блоки, не переписывая
/// образ целиком. Метаданные редакций (DISPLAYNAME/DESCRIPTION) при этом
/// сохраняются — в отличие от пересборки через export + capture.
class WindowsApplier
{
public:
    struct Result
    {
        bool ok = false;
        bool cancelled = false;
        QString error;
        QStringList log;
        QStringList warnings;
        int patchedWims = 0;   ///< Сколько WIM фактически изменено
    };

    using LogFn = std::function<void(const QString &line)>;
    /// Возвращает true, если отмена запрошена
    using CancelFn = std::function<bool()>;

    /// Выполнить правки WIM из плана на примонтированном разделе.
    /// Пустой список WIM-действий — успех без единой операции.
    static Result applyWimActions(const QList<TransformAction> &actions,
                                  const QString &mountPoint,
                                  const LogFn &log = {},
                                  const CancelFn &isCancelled = {});

    /// Номер образа внутри boot.wim: он там один
    static constexpr int kBootImageIndex = 1;

    /// Внятное объяснение вместо ошибки, если не хватает wimlib-imagex или reged
    static QString missingReason();
};

}  // namespace lufsus