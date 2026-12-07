# pwbench

Стенд на C++20 для сравнения хеширования тестовых входов на CPU и CUDA.
Поддерживает MD5, SHA-256, Argon2id, PBKDF2-HMAC-SHA256 и bcrypt. Для каждого
алгоритма доступны две стратегии: чтение словаря (`wordlist`) и генерация
строк фиксированной длины (`bruteforce`).

## Требования

- CMake 3.24 или новее
- Компилятор C++20
- libargon2 с заголовками (`libargon2-dev` в Debian/Ubuntu)
- OpenSSL Crypto с заголовками (`libssl-dev` в Debian/Ubuntu)
- Интернет для первой загрузки словаря

### Дополнительно для CUDA

- CUDA Toolkit с поддержкой C++20
- Совместимый хост-компилятор
- Для запуска: видеокарта и драйвер NVIDIA

## Сборка

### CPU

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPWBENCH_ENABLE_CUDA=OFF
cmake --build build --parallel
```

### CUDA

`120` — архитектура RTX 5070. Для другой карты укажите её compute capability
без точки.

```sh
cmake -S . -B build-cuda -DCMAKE_BUILD_TYPE=Release \
  -DPWBENCH_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=120
cmake --build build-cuda --parallel
```
