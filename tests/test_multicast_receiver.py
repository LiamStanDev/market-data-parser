import socket
import struct
import time

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 2)
MULTICAST_GROUP = ("239.255.0.1", 12345)
for i in range(10):
    msg = struct.pack("<cQIIIc", b"A", i, 1, 10000 + i, 100, b"B")
    sock.sendto(msg, MULTICAST_GROUP)
    time.sleep(0.1)
    print(f"Sent message {i}")
