#include <iostream>
#include <atomic>
#include <thread>
#include <chrono>
#include <mutex>

// Параметры моделирования
constexpr int MAX_CLIENTS = 10;     // максимальное количество клиентов
constexpr int CLIENT_DELAY_MS = 1000;   // частота прихода клиентов (1 сек)
constexpr int OPERATOR_DELAY_MS = 2000; // частота обслуживания (2 сек)

// Атомарный счётчик клиентов в очереди
std::atomic<int> queueCounter{0};

// Атомарный счётчик уже пришедших клиентов (всего)
std::atomic<int> totalArrived{0};

// Атомарный счётчик уже обслуженных клиентов
std::atomic<int> totalServed{0};

// Мьютекс только для синхронизации вывода в консоль (не для данных)
std::mutex coutMutex;

// =====================================================================
// Поток "клиент": приходит раз в секунду, пока не достигнут лимит
// =====================================================================
void clientThread(std::memory_order order) {
    while (totalArrived.load(std::memory_order_relaxed) < MAX_CLIENTS) {
        std::this_thread::sleep_for(std::chrono::milliseconds(CLIENT_DELAY_MS));

        // Атомарное увеличение счётчика очереди
        int inQueue = queueCounter.fetch_add(1, order) + 1;
        int arrived = totalArrived.fetch_add(1, std::memory_order_relaxed) + 1;

        {
            std::lock_guard<std::mutex> lk(coutMutex);
            std::cout << "[Клиент #" << arrived << "] пришёл. "
                      << "В очереди: " << inQueue << "\n";
        }
    }

    std::lock_guard<std::mutex> lk(coutMutex);
    std::cout << ">>> Клиенты закончились (всего пришло "
              << MAX_CLIENTS << ")\n";
}

// =====================================================================
// Поток "операционист": обслуживает раз в 2 секунды, пока есть клиенты
// =====================================================================
void operatorThread(std::memory_order order) {
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(OPERATOR_DELAY_MS));

        // Пытаемся атомарно уменьшить счётчик, только если он > 0
        // Используем CAS-цикл для безопасного декремента
        int current = queueCounter.load(order);
        bool success = false;
        while (current > 0) {
            if (queueCounter.compare_exchange_weak(
                    current, current - 1, order, std::memory_order_relaxed)) {
                success = true;
                break;
            }
            // current уже обновлён CAS, повторяем
        }

        if (success) {
            int served = totalServed.fetch_add(1, std::memory_order_relaxed) + 1;
            std::lock_guard<std::mutex> lk(coutMutex);
            std::cout << "[Операционист] обслужил клиента. "
                      << "Всего обслужено: " << served
                      << ", в очереди осталось: " << (current - 1) << "\n";
        } else {
            std::lock_guard<std::mutex> lk(coutMutex);
            std::cout << "[Операционист] очередь пуста, ожидание...\n";
        }

        // Условие завершения: все клиенты пришли и все обслужены
        if (totalArrived.load(std::memory_order_relaxed) >= MAX_CLIENTS &&
            totalServed.load(std::memory_order_relaxed) >= MAX_CLIENTS) {
            break;
        }
    }

    std::lock_guard<std::mutex> lk(coutMutex);
    std::cout << ">>> Операционист завершил работу. "
              << "Обслужено: " << totalServed.load() << "\n";
}

// =====================================================================
// Запуск симуляции с заданным memory_order
// =====================================================================
void runSimulation(const std::string& label, std::memory_order order) {
    std::cout << "\n========== " << label << " ==========\n";

    // Сбрасываем счётчики
    queueCounter.store(0);
    totalArrived.store(0);
    totalServed.store(0);

    auto start = std::chrono::steady_clock::now();

    std::thread tClient(clientThread, order);
    std::thread tOperator(operatorThread, order);

    tClient.join();
    tOperator.join();

    auto end = std::chrono::steady_clock::now();
    auto sec = std::chrono::duration<double>(end - start).count();

    std::cout << "Итог: пришло=" << totalArrived.load()
              << ", обслужено=" << totalServed.load()
              << ", в очереди=" << queueCounter.load()
              << ", время=" << sec << " с\n";
}

int main() {
    // Запускаем симуляцию с разными моделями упорядочивания памяти
    runSimulation("memory_order_seq_cst (строгая последовательность)",
                  std::memory_order_seq_cst);

    runSimulation("memory_order_acq_rel (захват/освобождение)",
                  std::memory_order_acq_rel);

    runSimulation("memory_order_relaxed (без упорядочивания)",
                  std::memory_order_relaxed);

    return 0;
}
