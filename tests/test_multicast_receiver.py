import random
import socket
import struct
import time

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 2)

MULTICAST_GROUP = ("239.255.0.1", 12345)

# 消息類型
MSG_ADD_ORDER = b"A"
MSG_DELETE_ORDER = b"D"
MSG_MODIFY_ORDER = b"M"
MSG_TRADE = b"T"

# 追蹤已建立的訂單
active_orders = {}  # order_id -> (symbol_id, price, quantity, side)
order_id_counter = 0
message_count = 0


def send_message(msg_type, order_id, symbol_id, price, quantity, side):
    global message_count
    msg = struct.pack("<cQIIIc", msg_type, order_id, symbol_id, price, quantity, side)
    sock.sendto(msg, MULTICAST_GROUP)
    message_count += 1


print("Starting random market data generator...")

for i in range(500):
    # 隨機選擇 symbol (1-5)
    symbol_id = random.randint(1, 5)

    # 隨機選擇消息類型
    msg_type = random.choice(
        [
            MSG_ADD_ORDER,
            MSG_ADD_ORDER,
            MSG_ADD_ORDER,
            MSG_DELETE_ORDER,
            MSG_MODIFY_ORDER,
            MSG_TRADE,
        ]
    )

    if msg_type == MSG_ADD_ORDER:
        # 新增訂單
        order_id_counter += 1
        order_id = order_id_counter
        quantity = random.randint(10, 500)  # 隨機數量
        side = random.choice([b"B", b"S"])  # 隨機買賣

        # Bid 價格較低，Ask 價格較高，避免 crossed market
        if side == b"B":
            price = random.randint(9000, 10000)  # Bid 較低
        else:
            price = random.randint(10000, 11000)  # Ask 較高

        send_message(MSG_ADD_ORDER, order_id, symbol_id, price, quantity, side)
        active_orders[order_id] = (symbol_id, price, quantity, side)
        print(
            f"ADD: order_id={order_id}, symbol={symbol_id}, price={price}, qty={quantity}, side={side.decode()}"
        )

    elif msg_type == MSG_DELETE_ORDER and active_orders:
        # 刪除現有訂單
        order_id = random.choice(list(active_orders.keys()))
        symbol_id, price, quantity, side = active_orders[order_id]

        send_message(MSG_DELETE_ORDER, order_id, symbol_id, price, quantity, side)
        del active_orders[order_id]
        print(f"DELETE: order_id={order_id}")

    elif msg_type == MSG_MODIFY_ORDER and active_orders:
        # 修改現有訂單
        order_id = random.choice(list(active_orders.keys()))
        symbol_id, price, old_quantity, side = active_orders[order_id]
        new_quantity = random.randint(10, 500)

        send_message(MSG_MODIFY_ORDER, order_id, symbol_id, price, new_quantity, side)
        active_orders[order_id] = (symbol_id, price, new_quantity, side)
        print(f"MODIFY: order_id={order_id}, new_qty={new_quantity}")

    elif msg_type == MSG_TRADE:
        # 成交
        order_id = order_id_counter + 1000000  # 用不同的 ID 範圍
        price = random.randint(9500, 10500)
        quantity = random.randint(10, 100)
        side = random.choice([b"B", b"S"])

        send_message(MSG_TRADE, order_id, symbol_id, price, quantity, side)
        print(f"TRADE: symbol={symbol_id}, price={price}, qty={quantity}")

    else:
        # 如果沒有活躍訂單，新增一個
        order_id_counter += 1
        order_id = order_id_counter
        quantity = random.randint(10, 500)
        side = random.choice([b"B", b"S"])

        # Bid 價格較低，Ask 價格較高，避免 crossed market
        if side == b"B":
            price = random.randint(9000, 10000)
        else:
            price = random.randint(10000, 11000)

        send_message(MSG_ADD_ORDER, order_id, symbol_id, price, quantity, side)
        active_orders[order_id] = (symbol_id, price, quantity, side)
        print(
            f"ADD: order_id={order_id}, symbol={symbol_id}, price={price}, qty={quantity}, side={side.decode()}"
        )

    # 隨機延遲
    time.sleep(random.uniform(0.001, 0.1))

print(f"\nSent {message_count} messages")
print(f"Active orders remaining: {len(active_orders)}")
