#!/usr/bin/env python3
"""
FL Serial Server (PC) for STM32F103 demo (no ESP-01S).

Protocol: see Core/Inc/fl_protocol.h

Usage:
  pip install pyserial numpy
  python fl_server_serial.py --port COM6 --baud 115200

Interactive commands:
  hello
  get
  setdp <clip> <sigma> <delta>
  label <0-5>
  step              # wait for one UPDATE, apply to global, push model back
  auto <label>      # send label then wait update then push model
  quit
"""

import argparse
import struct
import time

import serial


MAGIC0 = 0xA5
MAGIC1 = 0x5A

FL_MSG_HELLO_REQ = 0x01
FL_MSG_SET_LABEL = 0x02
FL_MSG_SET_DP = 0x03
FL_MSG_GET_MODEL = 0x04
FL_MSG_SET_MODEL = 0x05

FL_MSG_HELLO_RSP = 0x81
FL_MSG_MODEL_RSP = 0x84
FL_MSG_ACK = 0x85
FL_MSG_UPDATE = 0x86


def crc16_ccitt(data: bytes, init: int = 0xFFFF) -> int:
    crc = init
    for b in data:
        crc ^= (b << 8) & 0xFFFF
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def pack_frame(msg_type: int, payload: bytes) -> bytes:
    ln = len(payload)
    hdr = bytes([MAGIC0, MAGIC1, msg_type]) + struct.pack("<H", ln)
    crc = 0xFFFF
    crc = crc16_ccitt(hdr[2:], crc)  # type + len
    if payload:
        crc = crc16_ccitt(payload, crc)
    return hdr + payload + struct.pack("<H", crc)


def read_exact(ser: serial.Serial, n: int, timeout_s: float) -> bytes:
    end = time.time() + timeout_s
    out = bytearray()
    while len(out) < n and time.time() < end:
        chunk = ser.read(n - len(out))
        if chunk:
            out.extend(chunk)
        else:
            time.sleep(0.001)
    return bytes(out)


def recv_frame(ser: serial.Serial, timeout_s: float = 2.0):
    end = time.time() + timeout_s
    # Find magic
    state = 0
    while time.time() < end:
        b = ser.read(1)
        if not b:
            time.sleep(0.001)
            continue
        v = b[0]
        if state == 0:
            state = 1 if v == MAGIC0 else 0
        elif state == 1:
            if v == MAGIC1:
                break
            state = 0
    else:
        return None

    hdr_rest = read_exact(ser, 3, timeout_s)
    if len(hdr_rest) != 3:
        return None
    msg_type = hdr_rest[0]
    ln = struct.unpack("<H", hdr_rest[1:3])[0]
    payload = read_exact(ser, ln, timeout_s) if ln else b""
    crc_bytes = read_exact(ser, 2, timeout_s)
    if len(crc_bytes) != 2:
        return None
    crc_rx = struct.unpack("<H", crc_bytes)[0]

    # verify crc over (type+len+payload)
    crc = 0xFFFF
    crc = crc16_ccitt(bytes([msg_type]) + struct.pack("<H", ln), crc)
    if payload:
        crc = crc16_ccitt(payload, crc)
    if crc != crc_rx:
        return None
    return msg_type, payload


def send(ser: serial.Serial, msg_type: int, payload: bytes = b""):
    ser.write(pack_frame(msg_type, payload))
    ser.flush()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True)
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--server_lr", type=float, default=1.0, help="server-side lr applied to received gradients")
    args = ap.parse_args()

    ser = serial.Serial(args.port, args.baud, timeout=0.05)
    print(f"[PC] Opened {args.port} @ {args.baud}")
    # Give Windows/USB-Serial a brief moment to settle
    time.sleep(0.2)

    global_model = None  # 78 float32

    def wait_ack(tag: str, timeout=5.0):
        msg = recv_frame(ser, timeout)
        if not msg:
            print("[PC] ACK timeout")
            return
        t, p = msg
        if t == FL_MSG_ACK:
            print(f"[PC] ACK: {p.decode(errors='ignore')}")
        else:
            print(f"[PC] Unexpected msg: {t:#x}")

    def do_hello():
        # Drop any stale bytes (e.g., from previous runs / partial frames)
        try:
            ser.reset_input_buffer()
        except Exception:
            pass
        send(ser, FL_MSG_HELLO_REQ)
        msg = recv_frame(ser, 5.0)
        if not msg:
            print("[PC] No HELLO_RSP")
            return
        t, p = msg
        if t != FL_MSG_HELLO_RSP:
            print(f"[PC] Unexpected: {t:#x}")
            return
        print("[PC] HELLO:", p.decode(errors="ignore"))

    def do_get():
        nonlocal global_model
        try:
            ser.reset_input_buffer()
        except Exception:
            pass
        send(ser, FL_MSG_GET_MODEL)
        msg = recv_frame(ser, 5.0)
        if not msg:
            # one quick retry (device might be busy sampling/I2C for a moment)
            send(ser, FL_MSG_GET_MODEL)
            msg = recv_frame(ser, 5.0)
        if not msg:
            print("[PC] No MODEL_RSP")
            return
        t, p = msg
        if t != FL_MSG_MODEL_RSP:
            print(f"[PC] Unexpected: {t:#x}")
            return
        if len(p) != 78 * 4:
            print("[PC] Bad model payload len:", len(p))
            return
        global_model = list(struct.unpack("<78f", p))
        print("[PC] Got model (78 floats).")

    def do_setdp(clip, sigma, delta):
        payload = struct.pack("<3f", float(clip), float(sigma), float(delta))
        send(ser, FL_MSG_SET_DP, payload)
        wait_ack("DP")

    def do_label(lab: int):
        try:
            ser.reset_input_buffer()
        except Exception:
            pass
        send(ser, FL_MSG_SET_LABEL, bytes([lab & 0xFF]))
        wait_ack("LBL")

    def do_push_model():
        if global_model is None:
            print("[PC] No global model yet. Run `get` first.")
            return
        # Drop stale bytes before sending a large frame
        try:
            ser.reset_input_buffer()
        except Exception:
            pass
        payload = struct.pack("<78f", *global_model)
        send(ser, FL_MSG_SET_MODEL, payload)
        # SET_MODEL is a large frame; allow more time for the device to parse and ACK.
        msg = recv_frame(ser, 15.0)
        if msg and msg[0] == FL_MSG_ACK:
            print(f"[PC] ACK: {msg[1].decode(errors='ignore')}")
            return
        print("[PC] ACK timeout (SET). Retrying SET_MODEL once...")
        try:
            ser.reset_input_buffer()
        except Exception:
            pass
        send(ser, FL_MSG_SET_MODEL, payload)
        msg = recv_frame(ser, 15.0)
        if msg and msg[0] == FL_MSG_ACK:
            print(f"[PC] ACK: {msg[1].decode(errors='ignore')}")
        else:
            print("[PC] ACK timeout (SET) after retry.")

    def do_step():
        nonlocal global_model
        if global_model is None:
            print("[PC] No global model yet. Run `get` first.")
            return
        print("[PC] Waiting for UPDATE from client (move device to collect a window)...")
        msg = recv_frame(ser, timeout_s=15.0)
        if not msg:
            print("[PC] No UPDATE.")
            return
        t, p = msg
        if t != FL_MSG_UPDATE:
            print(f"[PC] Unexpected: {t:#x}")
            return
        # payload: u8 label, u32 step, f32 epsilon, 78*f32 grad
        if len(p) != (1 + 4 + 4 + 78 * 4):
            print("[PC] Bad UPDATE len:", len(p))
            return
        label = p[0]
        step = struct.unpack("<I", p[1:5])[0]
        eps = struct.unpack("<f", p[5:9])[0]
        grad = struct.unpack("<78f", p[9:])

        # Apply server update: w <- w - server_lr * grad
        lr = float(args.server_lr)
        global_model = [w - lr * g for w, g in zip(global_model, grad)]
        print(f"[PC] UPDATE received: label={label} step={step} eps~{eps:.3f}. Applied server_lr={lr}")
        do_push_model()

    print("\nCommands: hello | get | setdp C sigma delta | label k | step | auto k | quit\n")
    while True:
        try:
            cmd = input("fl> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not cmd:
            continue
        parts = cmd.split()
        if parts[0] in ("quit", "exit"):
            break
        elif parts[0] == "hello":
            do_hello()
        elif parts[0] == "get":
            do_get()
        elif parts[0] == "setdp" and len(parts) == 4:
            do_setdp(parts[1], parts[2], parts[3])
        elif parts[0] == "label" and len(parts) == 2:
            do_label(int(parts[1]))
        elif parts[0] == "step":
            do_step()
        elif parts[0] == "auto" and len(parts) == 2:
            lab = int(parts[1])
            do_label(lab)
            do_step()
        elif parts[0] == "push":
            do_push_model()
        else:
            print("Unknown command.")

    ser.close()


if __name__ == "__main__":
    main()


