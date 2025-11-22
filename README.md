# 行情數據解析器 (Market Data Parser)

## 項目簡介

構建一個極低延遲的 C++ 數據解析器，用於處理來自 UDP Multicast 的市場行情數據（模擬 ITCH-like 協議）。利用 **多線程** 和 **Lock-free** 機制來隔離 I/O 和處理邏輯，最大限度減少延遲。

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
enum class MessageType : uint8_t {
    ADD_ORDER    = 'A',
    DELETE_ORDER = 'D',
    MODIFY_ORDER = 'M',
    TRADE        = 'T'
};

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

struct PriceLevel {
    uint32_t price;
    uint32_t quantity;
    uint32_t order_count;
};
```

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
