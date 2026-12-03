# pwbench

Стенд на C++20 для сравнения хеширования тестовых входов на CPU и CUDA.
Поддерживает MD5, SHA-256, Argon2id, PBKDF2-HMAC-SHA256 и bcrypt. Для каждого
алгоритма доступны две стратегии: чтение словаря (`wordlist`) и генерация
строк фиксированной длины (`bruteforce`).

## Сборка

**Общие требования:**

- CMake ≥ 3.24
- Компилятор с поддержкой C++20
- libargon2 с заголовками (`libargon2-dev` в Debian и Ubuntu)
- OpenSSL Crypto с заголовками (`libssl-dev` в Debian и Ubuntu)

### CPU

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### CUDA

**Дополнительные требования:**

- CUDA Toolkit с поддержкой C++20
- Совместимый хост-компилятор
- NVIDIA GPU для запуска
- Драйвер NVIDIA для запуска

В примере `120` — архитектура RTX 5070. Для другой GPU укажите её compute
capability без точки.

```bash
cmake -S . -B build-cuda -DCMAKE_BUILD_TYPE=Release \
  -DPWBENCH_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=120
cmake --build build-cuda --parallel
ctest --test-dir build-cuda --output-on-failure
```

Первая сборка `pwbench` загружает словарь SecLists и проверяет его SHA-256.
Исправная локальная копия используется повторно. Для тестов CMake использует
установленный GoogleTest или загружает его при конфигурации. Чтобы отключить
тесты, передайте `-DBUILD_TESTING=OFF`.

## Запуск

```bash
./build/src/app/pwbench --help
./build/src/app/pwbench --algorithm argon2id --backend cpu --help
```

Укажите `--algorithm`, `--strategy`, `--backend` и тестовый `--password`.
У селекторов нет значений по умолчанию. Неподдерживаемое сочетание возвращает
ошибку, а не переключается на другой бэкенд. Используйте синтетические пароли:
аргументы CLI могут быть видны в списке процессов и истории оболочки.

Пример со своим словарём:

```bash
printf 'alpha\nbeta\ngamma\n' > build/inputs.txt
./build/src/app/pwbench --algorithm sha256 --strategy wordlist --backend cpu \
  --password beta --wordlist build/inputs.txt
```

Если `--wordlist` не указан, используется `data/Most-Popular-Letter-Passes.txt`
из каталога сборки. Путь задан при сборке; при переносе бинарника передайте
`--wordlist` явно. Каждая строка — один вход; пустые строки и пробелы
сохраняются.

Пример генерации коротких синтетических входов на хосте с хешированием на GPU:

```bash
./build-cuda/src/app/pwbench --algorithm md5 --strategy bruteforce --backend cuda \
  --password ba --alphabet ab --length 2
```

Для `bruteforce` обязательны непустой `--alphabet` из различных байтов и
`--length` в байтах. Длина `0` даёт один пустой вход. `--work-size` задаёт
максимум входов в задании на хосте (по умолчанию 8192), а не размер CUDA-батча.

### Параметры

| Сочетание | Параметры по умолчанию |
|---|---|
| CPU | `--threads 1` |
| CUDA | `--device 0`, `--batch-size 65536`, `--batch-bytes 8388608` |
| Argon2id | `--memory-kib 65536`, `--iterations 3`, `--lanes 1` |
| Argon2id на CUDA | `--workspace-mib 1024` — бюджет рабочих буферов одной сессии, не всей VRAM |
| PBKDF2-HMAC-SHA256 (`pbkdf2-sha256`) | `--iterations 100000` |
| bcrypt (`$2b$`) | `--cost 12` (диапазон 4–31); вход до 72 байт без усечения |

### Результат

CLI готовит `target_hash` из `--password` до замера. `checks` — число
выполненных проверок, `elapsed_ns` — время исполнителя вместе с подготовкой
воркеров, получением входов и хешированием. На CUDA в него входят упаковка,
передачи и синхронизация; `checks` включает весь завершённый батч даже при
совпадении. Это не время одного ядра GPU. Для сравнения времени используйте
одинаковые входы и число проверок; первый запуск CUDA сравнивайте отдельно.

Коды завершения: `0` — совпадение или справка; `1` — источник исчерпан без
совпадения; `2` — ошибка. **bcrypt только измеряет хеширование:** `--password`
задаёт контрольный вход для `target_hash`, совпадения не ищутся. При успешной
обработке всех входов bcrypt возвращает `status: exhausted` и код `1`.

## Разработка

Контракты, регистрация модулей и границы измерений: [архитектура](docs/architecture.md).
Цель `format-check` доступна, если при конфигурации найден `clang-format`:

```bash
cmake --build build --target format-check
```
