#!/usr/bin/env python3
"""Relay TCP simples para salas Buckshot Online. Python 3.10+, sem dependencias externas."""
import socket, threading, secrets, string

rooms = {}
lock = threading.Lock()
ALPHABET = string.ascii_uppercase + string.digits

def line(sock):
    data = bytearray()
    while len(data) < 8192:
        part = sock.recv(1)
        if not part: return None
        if part == b'\n': return data.decode('ascii', 'replace').strip()
        data.extend(part)
    return None

def send(sock, text):
    sock.sendall((text + '\n').encode('ascii'))

def client(conn, addr):
    room = None
    try:
        hello = line(conn)
        if hello == 'CREATE':
            with lock:
                while True:
                    room = ''.join(secrets.choice(ALPHABET) for _ in range(6))
                    if room not in rooms: break
                rooms[room] = [conn]
            send(conn, 'ROOM ' + room)
        elif hello and hello.startswith('JOIN '):
            room = hello[5:].strip().upper()
            with lock:
                peers = rooms.get(room)
                if not peers or len(peers) != 1:
                    send(conn, 'ERR ROOM_UNAVAILABLE'); return
                peers.append(conn)
                host = peers[0]
            send(conn, 'OK')
            try: send(host, 'PEER_JOINED')
            except OSError: pass
        else:
            send(conn, 'ERR BAD_HANDSHAKE'); return

        while True:
            msg = line(conn)
            if msg is None: break
            if not (msg.startswith('ACT ') or msg.startswith('STATE ')):
                continue
            with lock: peers = list(rooms.get(room, []))
            for peer in peers:
                if peer is not conn:
                    try: send(peer, msg)
                    except OSError: pass
    except (OSError, ConnectionError):
        pass
    finally:
        with lock:
            if room in rooms:
                peers = rooms[room]
                if conn in peers: peers.remove(conn)
                for peer in peers:
                    try: send(peer, 'PEER_LEFT')
                    except OSError: pass
                if not peers: rooms.pop(room, None)
        try: conn.close()
        except OSError: pass

def main():
    host = '0.0.0.0'; port = 27840
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((host, port)); srv.listen(32)
    print(f'Buckshot relay listening on {host}:{port}')
    while True:
        conn, addr = srv.accept()
        threading.Thread(target=client, args=(conn, addr), daemon=True).start()

if __name__ == '__main__': main()
