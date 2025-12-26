#!/bin/bash

echo "=== Тестирование AsyncHttpProxy ==="

echo "1. Остановка старых процессов..."
pkill -f AsyncHttpProxy 2>/dev/null || true
pkill -f "nc -l" 2>/dev/null || true
sleep 1

echo "2. Проверка портов..."
if command -v ss &> /dev/null; then
    if ss -tln | grep -q ":5555 "; then
        echo "ОШИБКА: Порт 5555 занят"
        exit 1
    fi
    if ss -tln | grep -q ":8000 "; then
        echo "ОШИБКА: Порт 8000 занят"
        exit 1
    fi
fi

cd build

echo "3. Запуск proxy на порту 5555..."
./AsyncHttpProxy 5555 &
PROXY_PID=$!
sleep 2 

echo "4. Запуск тестового сервера на порту 8000..."
python3 -c '
import sys
sys.stdout.write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 4096\r\n\r\n" + "A"*4096)
sys.stdout.flush()
' | nc -l -p 8000 &
SERVER_PID=$!
sleep 1

echo "5. Тестирование через wget..."
wget -e use_proxy=yes -e http_proxy=127.0.0.1:5555 http://127.0.0.1:8000 -O test.html 2>&1 | grep -E "(connected|Length|saved)"

echo "6. Проверка результата..."
if [ -f test.html ]; then
    FILESIZE=$(wc -c < test.html)
    echo "Размер файла: $FILESIZE байт"
    
    if [ $FILESIZE -eq 4096 ]; then
        echo "✅ ТЕСТ ПРОЙДЕН!"
    else
        echo "❌ ТЕСТ НЕ ПРОЙДЕН: ожидалось 4096, получили $FILESIZE"
        FAILED=1
    fi
else
    echo "❌ Файл не создан"
    FAILED=1
fi

echo "7. Очистка..."
kill $PROXY_PID 2>/dev/null || true
kill $SERVER_PID 2>/dev/null || true
rm -f test.html

if [ -z "$FAILED" ]; then
    echo "=== Тест завершен успешно ==="
    exit 0
else
    echo "=== Тест завершен с ошибками ==="
    exit 1
fi