# 高性能行情數據解析器 (High-Performance Market Data Parser)

## 項目簡介

構建一個極低延遲的 C++ 數據解析器，用於處理來自 UDP Multicast 的市場行情數據（模擬 ITCH-like 協議）。利用 **多線程** 和 **Lock-free** 機制來隔離 I/O 和處理邏輯，最大限度減少延遲。

---

## 核心技能點

| 技能類別 | 關鍵技術點 | 學習目標 |
| :--- | :--- | :--- |
| **構建** | CMake | 項目配置、依賴管理 (`spdlog`, `fmt`) |
| **網路** | Linux Socket (UDP Multicast) | `IP_ADD_MEMBERSHIP`, `SO_RCVBUF` 優化 |
| **併發** | Producer-Consumer | I/O 線程與處理線程隔離 |
| **現代 C++** | C++17 | `structured bindings`, `std::optional` |
| **數據結構** | Lock-free Queue | 無鎖線程間通信 |

---

## 項目架構

```
market_data_parser/
├── CMakeLists.txt              # CMake 配置
├── README.md
├── include/
│   ├── common/
│   │   ├── Types.h             # 數據結構定義
│   │   └── LockFreeQueue.h     # 無鎖隊列
│   ├── network/
│   │   └── UdpMulticastReceiver.h
│   ├── parser/
│   │   └── MessageParser.h
│   └── processing/
│       ├── OrderBook.h
│       └── MetricCalculator.h
└── src/
    ├── main.cpp                # 入口點
    ├── network/
    │   └── UdpMulticastReceiver.cpp
    ├── parser/
    │   └── MessageParser.cpp
    └── processing/
        ├── OrderBook.cpp
        └── MetricCalculator.cpp
```

---

## 實現模塊詳解

### 1. Types.h - 數據類型定義

定義所有核心數據結構：

```cpp
// 消息類型枚舉
enum class MessageType : uint8_t {
    ADD_ORDER    = 'A',
    DELETE_ORDER = 'D',
    MODIFY_ORDER = 'M',
    TRADE        = 'T'
};

// 訂單結構體 - 使用 packed 確保內存佈局
#pragma pack(push, 1)
struct OrderMessage {
    MessageType type;
    uint64_t    order_id;
    uint32_t    symbol_id;
    uint32_t    price;      // 定點數，例如 price * 10000
    uint32_t    quantity;
    char        side;       // 'B' = Buy, 'S' = Sell
};
#pragma pack(pop)

// 訂單簿層級
struct PriceLevel {
    uint32_t price;
    uint32_t quantity;
    uint32_t order_count;
};
```

**學習重點**：

- `#pragma pack` 控制結構體對齊
- 定點數表示價格（避免浮點運算）
- `enum class` 類型安全

---

### 2. LockFreeQueue.h - 無鎖隊列

實現單生產者單消費者 (SPSC) 無鎖隊列：

```cpp
template <typename T, size_t Capacity>
class LockFreeQueue {
public:
    bool push(const T& item) {
        size_t current_tail = tail_.load(std::memory_order_relaxed);
        size_t next_tail = (current_tail + 1) % Capacity;
        
        // 檢查是否滿
        if (next_tail == head_.load(std::memory_order_acquire)) {
            return false;
        }
        
        buffer_[current_tail] = item;
        tail_.store(next_tail, std::memory_order_release);
        return true;
    }
    
    std::optional<T> pop() {
        size_t current_head = head_.load(std::memory_order_relaxed);
        
        // 檢查是否空
        if (current_head == tail_.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        
        T item = buffer_[current_head];
        head_.store((current_head + 1) % Capacity, std::memory_order_release);
        return item;
    }

private:
    std::array<T, Capacity> buffer_;
    alignas(64) std::atomic<size_t> head_{0};  // Cache line 對齊
    alignas(64) std::atomic<size_t> tail_{0};
};
```

**學習重點**：

- `std::atomic` 和 memory ordering
- `alignas(64)` 避免 false sharing
- Ring buffer 實現
- `std::optional` 處理空隊列

---

### 3. UdpMulticastReceiver - 網路接收器

市場行情數據通常通過 UDP 組播協議發送。這種機制允許數據源（例如交易所）只發送一次數據包，但可以被網絡中所有訂閱了該組播地址的接收者同時收到。

```cpp
class UdpMulticastReceiver {
public:
    UdpMulticastReceiver(const std::string& multicast_ip, 
                         uint16_t port,
                         const std::string& interface_ip = "0.0.0.0");
    ~UdpMulticastReceiver();
    
    // 阻塞接收，返回字節數
    ssize_t receive(char* buffer, size_t buffer_size);
    
    // 設置接收緩衝區大小
    void setReceiveBufferSize(int size);

private:
    int socket_fd_;
    void joinMulticastGroup(const std::string& multicast_ip,
                           const std::string& interface_ip);
};
```

**實現要點**：

```cpp
// 創建 UDP socket
socket_fd_ = socket(AF_INET, SOCK_DGRAM, 0);

// 允許地址重用
int reuse = 1;
setsockopt(socket_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

// 綁定端口
sockaddr_in addr{};
addr.sin_family = AF_INET;
addr.sin_port = htons(port);
addr.sin_addr.s_addr = htonl(INADDR_ANY);
bind(socket_fd_, (sockaddr*)&addr, sizeof(addr));

// 加入 Multicast 組
ip_mreq mreq{};
inet_pton(AF_INET, multicast_ip.c_str(), &mreq.imr_multiaddr);
inet_pton(AF_INET, interface_ip.c_str(), &mreq.imr_interface);
setsockopt(socket_fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));

// 增大接收緩衝區 (重要！減少丟包)
int buffer_size = 8 * 1024 * 1024;  // 8MB
setsockopt(socket_fd_, SOL_SOCKET, SO_RCVBUF, &buffer_size, sizeof(buffer_size));
```

**學習重點**：

- `IP_ADD_MEMBERSHIP` 加入組播
- `SO_RCVBUF` 設置足夠大的緩衝區
- 網絡字節序轉換 (`htons`, `htonl`)

---

### 4. MessageParser - 消息解析器

```cpp
class MessageParser {
public:
    // 解析原始數據包，返回解析結果
    std::optional<OrderMessage> parse(const char* data, size_t length);
    
private:
    // 解析不同消息類型
    OrderMessage parseAddOrder(const char* data);
    OrderMessage parseDeleteOrder(const char* data);
    OrderMessage parseModifyOrder(const char* data);
};
```

**實現要點**：

```cpp
std::optional<OrderMessage> MessageParser::parse(const char* data, size_t length) {
    if (length < sizeof(MessageType)) {
        return std::nullopt;
    }
    
    auto type = static_cast<MessageType>(data[0]);
    
    switch (type) {
        case MessageType::ADD_ORDER:
            if (length < sizeof(OrderMessage)) return std::nullopt;
            return parseAddOrder(data);
        case MessageType::DELETE_ORDER:
            // ...
        default:
            return std::nullopt;
    }
}

OrderMessage MessageParser::parseAddOrder(const char* data) {
    OrderMessage msg;
    // 直接內存拷貝（因為結構體是 packed 的）
    std::memcpy(&msg, data, sizeof(OrderMessage));
    return msg;
}
```

**學習重點**：

- `std::optional` 處理解析失敗
- `std::memcpy` 高效數據拷貝
- 類型安全的消息處理

---

### 5. OrderBook - 訂單簿

```cpp
class OrderBook {
public:
    void addOrder(uint64_t order_id, uint32_t price, 
                  uint32_t quantity, char side);
    void deleteOrder(uint64_t order_id);
    void modifyOrder(uint64_t order_id, uint32_t new_quantity);
    
    // 獲取最佳買賣價
    std::optional<uint32_t> getBestBid() const;
    std::optional<uint32_t> getBestAsk() const;
    
    // 獲取價格層級
    std::vector<PriceLevel> getBidLevels(size_t depth) const;
    std::vector<PriceLevel> getAskLevels(size_t depth) const;

private:
    // Order ID -> Order 快速查找
    std::unordered_map<uint64_t, Order> orders_;
    
    // 價格層級 (sorted)
    std::map<uint32_t, PriceLevel, std::greater<>> bids_;  // 降序
    std::map<uint32_t, PriceLevel> asks_;                  // 升序
};
```

**學習重點**：

- `std::map` 自動排序價格層級
- `std::unordered_map` O(1) 訂單查找
- `std::greater<>` 自定義排序

---

### 6. MetricCalculator - 指標計算器

```cpp
class MetricCalculator {
public:
    // 計算 VWAP (Volume-Weighted Average Price)
    double calculateVWAP(uint32_t symbol_id) const;
    
    // 計算 Spread (Best Ask - Best Bid)
    std::optional<uint32_t> calculateSpread(const OrderBook& book) const;
    
    // 更新交易數據
    void onTrade(uint32_t symbol_id, uint32_t price, uint32_t quantity);

private:
    // Symbol -> (累計價值, 累計數量)
    std::unordered_map<uint32_t, std::pair<double, uint64_t>> vwap_data_;
};
```

**VWAP 計算公式**：

```cpp
double MetricCalculator::calculateVWAP(uint32_t symbol_id) const {
    auto it = vwap_data_.find(symbol_id);
    if (it == vwap_data_.end() || it->second.second == 0) {
        return 0.0;
    }
    
    auto [total_value, total_volume] = it->second;  // structured binding
    return total_value / total_volume;
}

void MetricCalculator::onTrade(uint32_t symbol_id, uint32_t price, uint32_t quantity) {
    auto& [total_value, total_volume] = vwap_data_[symbol_id];
    total_value += static_cast<double>(price) * quantity;
    total_volume += quantity;
}
```

**學習重點**：

- Structured bindings (`auto [a, b] = ...`)
- VWAP 公式：`Σ(Price × Volume) / Σ(Volume)`

---

### 7. main.cpp - 主程序 (線程協調)

```cpp
#include <thread>
#include <atomic>
#include <spdlog/spdlog.h>

int main() {
    // 初始化日誌
    spdlog::set_level(spdlog::level::info);
    
    // 創建無鎖隊列
    LockFreeQueue<std::vector<char>, 65536> packet_queue;
    
    // 原子停止標誌
    std::atomic<bool> running{true};
    
    // 創建組件
    UdpMulticastReceiver receiver("239.255.0.1", 12345);
    MessageParser parser;
    std::unordered_map<uint32_t, OrderBook> order_books;
    MetricCalculator calculator;
    
    // Producer 線程 - 接收網絡數據
    std::thread producer([&]() {
        std::vector<char> buffer(65536);
        
        while (running.load(std::memory_order_relaxed)) {
            ssize_t bytes = receiver.receive(buffer.data(), buffer.size());
            if (bytes > 0) {
                buffer.resize(bytes);
                if (!packet_queue.push(buffer)) {
                    spdlog::warn("Queue full, dropping packet");
                }
                buffer.resize(65536);
            }
        }
    });
    
    // Consumer 線程 - 處理數據
    std::thread consumer([&]() {
        while (running.load(std::memory_order_relaxed)) {
            auto packet = packet_queue.pop();
            if (!packet) {
                // 隊列空，可以 yield 或 spin
                std::this_thread::yield();
                continue;
            }
            
            // 解析消息
            auto msg = parser.parse(packet->data(), packet->size());
            if (!msg) {
                continue;
            }
            
            // 更新訂單簿
            auto& book = order_books[msg->symbol_id];
            switch (msg->type) {
                case MessageType::ADD_ORDER:
                    book.addOrder(msg->order_id, msg->price, 
                                  msg->quantity, msg->side);
                    break;
                case MessageType::DELETE_ORDER:
                    book.deleteOrder(msg->order_id);
                    break;
                // ...
            }
            
            // 計算指標
            if (auto spread = calculator.calculateSpread(book)) {
                spdlog::info("Symbol {}: Spread = {}", 
                            msg->symbol_id, *spread);
            }
        }
    });
    
    // 等待退出信號 (簡化處理)
    std::this_thread::sleep_for(std::chrono::seconds(60));
    running.store(false, std::memory_order_relaxed);
    
    producer.join();
    consumer.join();
    
    return 0;
}
```

---

## CMakeLists.txt 配置

```cmake
cmake_minimum_required(VERSION 3.16)
project(market_data_parser LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 編譯優化
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# 依賴
find_package(spdlog REQUIRED)
find_package(fmt REQUIRED)

# 頭文件目錄
include_directories(${PROJECT_SOURCE_DIR}/include)

# 源文件
set(SOURCES
    src/main.cpp
    src/network/UdpMulticastReceiver.cpp
    src/parser/MessageParser.cpp
    src/processing/OrderBook.cpp
    src/processing/MetricCalculator.cpp
)

# 可執行文件
add_executable(${PROJECT_NAME} ${SOURCES})

# 鏈接庫
target_link_libraries(${PROJECT_NAME} PRIVATE
    spdlog::spdlog
    fmt::fmt
    pthread
)
```

---

## 構建與運行

```bash
# 安裝依賴 (Ubuntu)
sudo apt install libspdlog-dev libfmt-dev

# 構建
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)

# 運行
./market_data_parser
```

---

## 測試用模擬數據發送器

可以創建一個簡單的 Python 腳本來發送測試數據：

```python
import socket
import struct
import time

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 2)

MULTICAST_GROUP = ('239.255.0.1', 12345)

# 發送 ADD_ORDER 消息
# Format: type(1) + order_id(8) + symbol_id(4) + price(4) + quantity(4) + side(1)
for i in range(1000):
    msg = struct.pack('<cQIIIc', 
                      b'A',           # type
                      i,              # order_id
                      1,              # symbol_id
                      10000 + i,      # price
                      100,            # quantity
                      b'B')           # side
    sock.sendto(msg, MULTICAST_GROUP)
    time.sleep(0.001)
```

---

## 學習路線建議

### 第一階段：基礎搭建

1. 設置 CMake 項目結構
2. 實現 `Types.h` 數據結構
3. 實現基本的 `UdpMulticastReceiver`
4. 測試能否接收 UDP 數據

### 第二階段：核心功能

5. 實現 `MessageParser`
6. 實現 `OrderBook` 基本操作
7. 單線程測試解析和訂單簿更新

### 第三階段：性能優化

8. 實現 `LockFreeQueue`
9. 實現 Producer-Consumer 架構
10. 添加 `MetricCalculator`

### 第四階段：完善

11. 添加日誌 (spdlog)
12. 錯誤處理完善
13. 性能測試和調優

---

## 進階優化方向

- **CPU Affinity**：將線程綁定到特定 CPU 核心
- **Huge Pages**：減少 TLB miss
- **Kernel Bypass**：使用 DPDK 或 Solarflare OpenOnload
- **更複雜的訂單簿**：支持 Price-Time Priority
- **多 Symbol 並行處理**：每個 Symbol 一個訂單簿線程

---

## 參考資料

- [NASDAQ ITCH Protocol Specification](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf)
- [Lock-Free Programming](https://preshing.com/20120612/an-introduction-to-lock-free-programming/)
- [C++ Concurrency in Action](https://www.manning.com/books/c-plus-plus-concurrency-in-action)
