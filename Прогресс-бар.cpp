#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <mutex>
#include <atomic>
#include <iomanip>
#include <sstream>

// Глобальный мьютекс для синхронизации вывода
std::mutex coutMutex;

// Количество потоков и длина расчёта (длина прогресс-бара)
const int THREAD_COUNT = 5;
const int BAR_LENGTH = 30;

// Структура для хранения состояния каждого потока
struct ThreadState {
    int progress = 0;          // текущий прогресс (от 0 до BAR_LENGTH)
    bool finished = false;     // завершён ли расчёт
    double elapsedMs = 0.0;    // затраченное время в мс
    std::thread::id tid;       // идентификатор потока
};

std::vector<ThreadState> states(THREAD_COUNT);
std::atomic<bool> allDone{false};

// Функция отрисовки всех прогресс-баров
void redraw() {
    std::lock_guard<std::mutex> lock(coutMutex);
    // Перемещаем курсор в начало блока (поднимаемся на THREAD_COUNT строк)
    std::cout << "\033[" << THREAD_COUNT << "A";
    for (int i = 0; i < THREAD_COUNT; ++i) {
        std::cout << "\33[2K\r"; // очистить строку
        std::cout << "Поток №" << std::setw(2) << (i + 1)
                  << " [ID: " << states[i].tid << "] [";
        for (int j = 0; j < BAR_LENGTH; ++j) {
            std::cout << (j < states[i].progress ? '#' : '.');
        }
        std::cout << "] " << std::setw(3)
                  << (states[i].progress * 100 / BAR_LENGTH) << "%";
        if (states[i].finished) {
            std::cout << " | Время: " << std::fixed << std::setprecision(2)
                      << states[i].elapsedMs << " мс";
        }
        std::cout << "\n";
    }
    std::cout.flush();
}

// Рабочая функция потока — имитация "расчёта"
void worker(int index, int delayMs) {
    auto start = std::chrono::steady_clock::now();
    states[index].tid = std::this_thread::get_id();

    for (int i = 1; i <= BAR_LENGTH; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
        states[index].progress = i;
    }

    auto end = std::chrono::steady_clock::now();
    states[index].elapsedMs =
        std::chrono::duration<double, std::milli>(end - start).count();
    states[index].finished = true;
}

// Поток-рендерер: периодически перерисовывает экран
void renderer() {
    while (!allDone.load()) {
        redraw();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    redraw(); // финальная отрисовка
}

int main() {
    // Резервируем строки для прогресс-баров
    for (int i = 0; i < THREAD_COUNT; ++i) {
        std::cout << "\n";
    }

    std::vector<std::thread> threads;
    threads.reserve(THREAD_COUNT);

    // Запускаем рабочие потоки с разной "скоростью" расчёта
    for (int i = 0; i < THREAD_COUNT; ++i) {
        int delay = 50 + i * 30; // разная задержка для наглядности
        threads.emplace_back(worker, i, delay);
    }

    // Запускаем поток отрисовки
    std::thread renderThread(renderer);

    // Ждём завершения всех расчётов
    for (auto& t : threads) t.join();

    allDone.store(true);
    renderThread.join();

    std::cout << "\nВсе потоки завершили работу.\n";
    return 0;
}
