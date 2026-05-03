#include <iostream>
#include <mutex>
#include <thread>
#include <string>
#include <chrono>

// Класс Data со скалярными данными и мьютексом
class Data {
public:
    int value;
    double weight;
    std::mutex mtx;

    Data(int v = 0, double w = 0.0) : value(v), weight(w) {}

    void print(const std::string& name) const {
        std::cout << name << ": value=" << value
                  << ", weight=" << weight << "\n";
    }
};

// =====================================================================
// Вариант 1: обмен через std::lock + std::lock_guard с std::adopt_lock
// =====================================================================
void swap_with_lock(Data& a, Data& b) {
    if (&a == &b) return; // защита от самообмена

    // Захватываем оба мьютекса без риска взаимной блокировки (deadlock)
    std::lock(a.mtx, b.mtx);

    // adopt_lock говорит, что мьютекс уже захвачен — guard просто освободит его
    std::lock_guard<std::mutex> lockA(a.mtx, std::adopt_lock);
    std::lock_guard<std::mutex> lockB(b.mtx, std::adopt_lock);

    std::swap(a.value, b.value);
    std::swap(a.weight, b.weight);
}

// =====================================================================
// Вариант 2: обмен через std::scoped_lock (C++17)
// =====================================================================
void swap_with_scoped_lock(Data& a, Data& b) {
    if (&a == &b) return;

    // scoped_lock сам гарантирует отсутствие deadlock и освобождение мьютексов
    std::scoped_lock lock(a.mtx, b.mtx);

    std::swap(a.value, b.value);
    std::swap(a.weight, b.weight);
}

// =====================================================================
// Вариант 3: обмен через std::unique_lock + std::lock с std::defer_lock
// =====================================================================
void swap_with_unique_lock(Data& a, Data& b) {
    if (&a == &b) return;

    // defer_lock — создаём unique_lock, но не захватываем мьютекс сразу
    std::unique_lock<std::mutex> lockA(a.mtx, std::defer_lock);
    std::unique_lock<std::mutex> lockB(b.mtx, std::defer_lock);

    // Атомарно захватываем оба мьютекса
    std::lock(lockA, lockB);

    std::swap(a.value, b.value);
    std::swap(a.weight, b.weight);
}

// =====================================================================
// Демонстрация работы
// =====================================================================
int main() {
    Data d1(1, 1.5);
    Data d2(2, 2.5);

    std::cout << "Исходное состояние:\n";
    d1.print("d1");
    d2.print("d2");

    // --- Тест варианта 1: std::lock ---
    std::cout << "\n[1] Обмен через std::lock + lock_guard:\n";
    std::thread t1(swap_with_lock, std::ref(d1), std::ref(d2));
    t1.join();
    d1.print("d1");
    d2.print("d2");

    // --- Тест варианта 2: std::scoped_lock ---
    std::cout << "\n[2] Обмен через std::scoped_lock:\n";
    std::thread t2(swap_with_scoped_lock, std::ref(d1), std::ref(d2));
    t2.join();
    d1.print("d1");
    d2.print("d2");

    // --- Тест варианта 3: std::unique_lock ---
    std::cout << "\n[3] Обмен через std::unique_lock:\n";
    std::thread t3(swap_with_unique_lock, std::ref(d1), std::ref(d2));
    t3.join();
    d1.print("d1");
    d2.print("d2");

    // --- Тест в условиях конкуренции: два потока меняют данные одновременно ---
    std::cout << "\n[4] Конкурентный обмен из двух потоков (10000 раз):\n";
    std::thread tA([&] {
        for (int i = 0; i < 10000; ++i) swap_with_scoped_lock(d1, d2);
    });
    std::thread tB([&] {
        // Меняем местами в обратном порядке — тест защиты от deadlock
        for (int i = 0; i < 10000; ++i) swap_with_scoped_lock(d2, d1);
    });
    tA.join();
    tB.join();

    std::cout << "После конкурентного обмена:\n";
    d1.print("d1");
    d2.print("d2");

    return 0;
}
