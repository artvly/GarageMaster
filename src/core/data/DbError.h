#pragma once

#include <QString>
#include <stdexcept>

namespace gm {

/// Ошибка при работе с БД (SQL-запрос не выполнился, нарушено ограничение и т. п.).
///
/// Соглашение слоя данных:
///   - «записи нет» — нормальная ситуация: std::optional / bool, без исключений;
///   - «запрос упал» — исключительная ситуация: бросается DbError.
///
/// ВАЖНО: Qt не пропускает исключения через цикл событий. В UI каждое обращение
/// к репозиториям/сервисам из слота нужно оборачивать в try/catch (DbError&).
class DbError : public std::runtime_error
{
public:
    explicit DbError(const QString& message)
        : std::runtime_error(message.toStdString())
        , m_message(message)
    {
    }

    /// Текст ошибки как QString — для вывода в QMessageBox.
    const QString& message() const noexcept { return m_message; }

private:
    QString m_message;
};

} // namespace gm
