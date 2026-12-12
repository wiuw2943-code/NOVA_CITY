#!/usr/bin/env python3
"""CGTE 0.9.9 asset encryption tool (ChaCha20, RFC 8439 — original code).

Encrypts model/texture assets for shipping inside the APK so casually
unzipping the APK does not yield usable models. This is obfuscation-grade
protection, NOT unbreakable DRM (the key lives in the native library).

Usage:
  python3 tools/encrypt_assets.py <file-or-dir> [...]   # encrypt in place -> *.cga
  python3 tools/encrypt_assets.py --decrypt <file.cga>  # decrypt (owner only)

The APK build ships assets/models/*.cga; the engine decrypts in memory via
engine/AssetCrypt.h. The key below MUST match AssetCrypt.h assetKey().
License files (LICENSE_*, CC0_1.0.txt) must stay readable — never encrypt them.
"""
import os, struct, sys

A = bytes([0x3A,0x91,0x0C,0xF7,0x55,0xB2,0x6D,0xE8,0x14,0xA9,0x7C,0x02,0xD5,0x48,0x9E,0x61])
B = bytes([0xC4,0x27,0x8F,0x19,0xAE,0x70,0xD3,0x5B,0x96,0x04,0xF1,0x6A,0x2D,0xB8,0x53,0x7E])
M = bytes([0xA5,0x3C,0x71,0x09,0xE2,0x84,0x1D,0xF6,0x4B,0x97,0x20,0xD8,0x63,0xAC,0x15,0xE9,
           0x58,0xB0,0x2E,0x76,0xC1,0x8D,0x34,0xFA,0x6F,0x17,0x9A,0xE4,0x51,0xB6,0x0B,0x83])
KEY = bytes([A[i] ^ M[i] for i in range(16)] + [B[i] ^ M[16 + i] ^ A[i] for i in range(16)])

def rotl(v, n): return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF

def chacha_block(st):
    x = list(st)
    def qr(a, b, c, d):
        x[a] = (x[a] + x[b]) & 0xFFFFFFFF; x[d] ^= x[a]; x[d] = rotl(x[d], 16)
        x[c] = (x[c] + x[d]) & 0xFFFFFFFF; x[b] ^= x[c]; x[b] = rotl(x[b], 12)
        x[a] = (x[a] + x[b]) & 0xFFFFFFFF; x[d] ^= x[a]; x[d] = rotl(x[d], 8)
        x[c] = (x[c] + x[d]) & 0xFFFFFFFF; x[b] ^= x[c]; x[b] = rotl(x[b], 7)
    for _ in range(10):
        qr(0,4,8,12); qr(1,5,9,13); qr(2,6,10,14); qr(3,7,11,15)
        qr(0,5,10,15); qr(1,6,11,12); qr(2,7,8,13); qr(3,4,9,14)
    return struct.pack('<16I', *[(x[i] + st[i]) & 0xFFFFFFFF for i in range(16)])

def chacha20(key, nonce, data):
    st = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574] + list(struct.unpack('<8I', key)) + [0] + list(struct.unpack('<3I', nonce))
    out = bytearray(); off = 0
    while off < len(data):
        ks = chacha_block(st); st[12] += 1
        n = min(64, len(data) - off)
        out += bytes(data[off + i] ^ ks[i] for i in range(n)); off += n
    return bytes(out)

def encrypt_file(path):
    data = open(path, 'rb').read()
    if data[:4] == b'CGA1':
        print(f'skip (already encrypted): {path}'); return
    nonce = os.urandom(12)
    open(path + '.cga', 'wb').write(b'CGA1' + nonce + chacha20(KEY, nonce, data))
    print(f'encrypted: {path} -> {path}.cga ({len(data)} bytes)')

def decrypt_file(path):
    data = open(path, 'rb').read()
    assert data[:4] == b'CGA1', 'not a CGA1 file'
    out = path[:-4] if path.endswith('.cga') else path + '.dec'
    open(out, 'wb').write(chacha20(KEY, data[4:16], data[16:]))
    print(f'decrypted: {path} -> {out}')

if __name__ == '__main__':
    args = sys.argv[1:]
    if not args:
        print(__doc__); sys.exit(1)
    if args[0] == '--decrypt':
        for p in args[1:]: decrypt_file(p)
    else:
        for p in args:
            if os.path.isdir(p):
                for root, _, files in os.walk(p):
                    for f in files:
                        if f.startswith('LICENSE') or f.endswith(('.txt', '.md', '.cga')): continue
                        encrypt_file(os.path.join(root, f))
            else:
                encrypt_file(p)
