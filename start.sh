#!/bin/bash

# Получаем директорию скрипта
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

# Массив для хранения PID запущенных процессов
PIDS=()

# Функция очистки (завершения всех процессов)
cleanup() {
    echo -e "\n\n⚠️  Получен сигнал завершения (Ctrl+C). Завершение процессов..."
    
    for pid in "${PIDS[@]}"; do
        if kill -0 "$pid" 2>/dev/null; then
            echo "🔴 Завершение процесса PID: $pid"
            kill -TERM "$pid" 2>/dev/null
        fi
    done
    
    # Ждём немного и при необходимости убиваем forcefully
    sleep 1
    for pid in "${PIDS[@]}"; do
        if kill -0 "$pid" 2>/dev/null; then
            echo "⚫ Принудительное завершение PID: $pid"
            kill -9 "$pid" 2>/dev/null
        fi
    done
    
    echo "✅ Все процессы завершены."
    exit 0
}

# Регистрируем обработчики сигналов
trap cleanup SIGINT SIGTERM EXIT

# Проверяем существование директории build
if [ ! -d "$BUILD_DIR" ]; then
    echo "❌ Ошибка: Директория build не найдена: $BUILD_DIR"
    exit 1
fi

# Переходим в директорию build
cd "$BUILD_DIR" || exit 1

# Список приложений
APPS=("client.exe" "heartbeat.exe" "text_server.exe")

echo "🚀 Запуск процессов из: $BUILD_DIR"
echo "----------------------------------------"

# Запускаем каждый процесс в фоне
for app in "${APPS[@]}"; do
    if [ -f "$app" ]; then
        # Запускаем в фоне и сохраняем PID
        "./$app" &
        PID=$!
        PIDS+=($PID)
        echo "✅ Запущен: $app (PID: $PID)"
    else
        echo "❌ Файл не найден: $app"
    fi
done

echo "----------------------------------------"
echo "📋 Запущено процессов: ${#PIDS[@]}"
echo "💡 Нажмите Ctrl+C для завершения всех процессов"
echo "----------------------------------------"

# Ожидаем завершения любого из дочерних процессов
# wait без аргументов ждёт все фоновые процессы
wait

# Если дошли сюда, значит процессы завершились
echo "🏁 Все процессы завершили работу."