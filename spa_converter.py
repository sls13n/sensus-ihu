#!/usr/bin/env python3
"""Extract or rebuild CommManager.exe spadata.dat certificate containers."""

from __future__ import annotations

import argparse
import base64
import hashlib
import sys
from pathlib import Path

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms

try:
    from cryptography.hazmat.decrepit.ciphers import modes
except ImportError:  # pragma: no cover - older cryptography
    from cryptography.hazmat.primitives.ciphers import modes


STATIC_SECRET_B64 = "pIwIMphD2t7YbkqCk1MDHO8ngi9AASejFXZwpRb+y+E="
OBFUSCATED_KEY_SOURCE = "LAKuNzYd&hbjkhyy1o=uXHUd#pKT1QH$"
OBFUSCATED_KEY_INDEXES = [1, 23, 27, 24, 21, 11, 8, 22, 16, 10, 25, 0]
AES_IV = bytes.fromhex("30206c1858abbbb21a74edd3a2dbb454")
PFX_OFFSET = 0xC0
PASSWORD_OFFSET = 0x40
PASSWORD_FIELD_SIZE = 0x80
AES_BLOCK_SIZE = 16


class SpaDataError(Exception):
    """Raised for invalid input or unsupported data."""


def _derive_static_secret_password() -> str:
    return "".join(OBFUSCATED_KEY_SOURCE[i] for i in OBFUSCATED_KEY_INDEXES)


def _cryptderivekey_sha1_aes256(password: str) -> bytes:
    """Replicate CryptoAPI CryptDeriveKey(CALG_AES_256) from a SHA-1 hash."""
    digest = hashlib.sha1(password.encode("utf-16le")).digest()
    padded_digest = digest + b"\x00" * (64 - len(digest))
    ipad_hash = hashlib.sha1(bytes(b ^ 0x36 for b in padded_digest)).digest()
    opad_hash = hashlib.sha1(bytes(b ^ 0x5C for b in padded_digest)).digest()
    return (ipad_hash + opad_hash)[:32]


def _aes_cfb8_transform(data: bytes, password: str, decrypt: bool) -> bytes:
    key = _cryptderivekey_sha1_aes256(password)
    cipher = Cipher(algorithms.AES(key), modes.CFB8(AES_IV))
    ctx = cipher.decryptor() if decrypt else cipher.encryptor()
    return ctx.update(data) + ctx.finalize()


def _pkcs7_unpad(data: bytes) -> bytes:
    if not data:
        raise SpaDataError("decrypted data is empty")
    pad_len = data[-1]
    if pad_len < 1 or pad_len > AES_BLOCK_SIZE:
        raise SpaDataError("invalid CryptoAPI padding")
    if data[-pad_len:] != bytes([pad_len]) * pad_len:
        raise SpaDataError("invalid CryptoAPI padding bytes")
    return data[:-pad_len]


def _pkcs7_pad(data: bytes) -> bytes:
    pad_len = AES_BLOCK_SIZE - (len(data) % AES_BLOCK_SIZE)
    return data + bytes([pad_len]) * pad_len


def recover_spadata_encryption_password() -> str:
    """Recover the static password used to encrypt/decrypt spadata.dat."""
    key_password = _derive_static_secret_password()
    encrypted = base64.b64decode(STATIC_SECRET_B64)
    decrypted = _aes_cfb8_transform(encrypted, key_password, decrypt=True)
    decrypted = _pkcs7_unpad(decrypted)
    try:
        return decrypted.decode("utf-16le")
    except UnicodeDecodeError as exc:
        raise SpaDataError("static secret did not decode as UTF-16LE") from exc


def parse_spadata(data: bytes) -> tuple[bytes, str, bytes]:
    if len(data) < PFX_OFFSET + AES_BLOCK_SIZE:
        raise SpaDataError("input is too small to be a spadata.dat file")
    encryption_password = recover_spadata_encryption_password()
    plaintext = _aes_cfb8_transform(data, encryption_password, decrypt=True)
    plaintext = _pkcs7_unpad(plaintext)
    if len(plaintext) < PFX_OFFSET:
        raise SpaDataError("decrypted spadata payload is too small")

    password_raw = plaintext[PASSWORD_OFFSET:PASSWORD_OFFSET + PASSWORD_FIELD_SIZE]
    pfx_password = password_raw.split(b"\x00", 1)[0].decode("ascii")
    pfx = plaintext[PFX_OFFSET:]
    if not pfx.startswith(b"\x30\x82"):
        raise SpaDataError("PFX payload does not start with an ASN.1 DER SEQUENCE")
    return pfx, pfx_password, plaintext


def build_spadata(pfx: bytes, pfx_password: str) -> bytes:
    if not pfx.startswith(b"\x30\x82"):
        raise SpaDataError("input PFX does not start with an ASN.1 DER SEQUENCE")
    password_bytes = pfx_password.encode("ascii")
    if len(password_bytes) >= PASSWORD_FIELD_SIZE:
        raise SpaDataError(f"PFX password must fit in {PASSWORD_FIELD_SIZE - 1} ASCII bytes")

    plaintext = bytearray(PFX_OFFSET + len(pfx))
    plaintext[PASSWORD_OFFSET:PASSWORD_OFFSET + len(password_bytes)] = password_bytes
    plaintext[PFX_OFFSET:] = pfx

    encryption_password = recover_spadata_encryption_password()
    return _aes_cfb8_transform(_pkcs7_pad(bytes(plaintext)), encryption_password, decrypt=False)


def _default_key_path(output_path: Path) -> Path:
    return output_path.with_name("spacert_key.txt")


def _read_key_file(path: Path) -> str:
    try:
        text = path.read_text(encoding="ascii")
    except UnicodeDecodeError as exc:
        raise SpaDataError(f"key file is not ASCII: {path}") from exc
    password = text.strip()
    if not password:
        raise SpaDataError(f"key file is empty: {path}")
    return password


def _write_key_file(path: Path, password: str, force: bool) -> None:
    _write_new_file(path, f"{password}\n".encode("ascii"), force)


def _write_new_file(path: Path, data: bytes, force: bool) -> None:
    if path.exists() and not force:
        raise SpaDataError(f"refusing to overwrite existing file: {path}")
    path.write_bytes(data)


def _validate_pfx(pfx: bytes, password: str) -> str:
    try:
        from cryptography.hazmat.primitives.serialization import pkcs12

        key, cert, cas = pkcs12.load_key_and_certificates(pfx, password.encode("ascii"))
        return f"valid PKCS#12: key={key is not None}, cert={cert is not None}, cas={len(cas or [])}"
    except Exception as exc:  # noqa: BLE001 - validation is informational
        return f"PKCS#12 validation failed: {exc}"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", required=True, type=Path, help="input spadata.dat or PFX")
    parser.add_argument("--output", required=True, type=Path, help="output PFX or spadata.dat")
    parser.add_argument("--rebuild", action="store_true", help="build spadata.dat from a PFX")
    parser.add_argument("--pfx-password", help="PFX password to store when rebuilding")
    parser.add_argument("--key-file", type=Path, help="spacert_key.txt path for password input/output")
    parser.add_argument("--no-key-file", action="store_true", help="do not write spacert_key.txt on extract")
    parser.add_argument("--force", action="store_true", help="allow overwriting --output")
    parser.add_argument("--no-validate", action="store_true", help="skip PKCS#12 validation on extract")
    args = parser.parse_args(argv)

    try:
        input_data = args.input.read_bytes()
        if args.rebuild:
            if args.pfx_password and args.key_file:
                raise SpaDataError("use either --pfx-password or --key-file, not both")
            pfx_password = args.pfx_password
            if not pfx_password:
                key_path = args.key_file or args.input.with_name("spacert_key.txt")
                pfx_password = _read_key_file(key_path)
            output_data = build_spadata(input_data, pfx_password)
            _write_new_file(args.output, output_data, args.force)
            print(f"wrote spadata.dat: {args.output} ({len(output_data)} bytes)")
            print(f"stored PFX password: {pfx_password}")
            print("spadata encryption password: recovered from embedded CommManager.exe logic")
            return 0

        pfx, pfx_password, plaintext = parse_spadata(input_data)
        _write_new_file(args.output, pfx, args.force)
        key_path = args.key_file or _default_key_path(args.output)
        if not args.no_key_file:
            _write_key_file(key_path, pfx_password, args.force)
        print(f"wrote PFX: {args.output} ({len(pfx)} bytes)")
        if not args.no_key_file:
            print(f"wrote key file: {key_path}")
        print(f"decrypted plaintext size: {len(plaintext)} bytes")
        print(f"PFX password: {pfx_password}")
        print("spadata encryption password: recovered from embedded CommManager.exe logic")
        if not args.no_validate:
            print(_validate_pfx(pfx, pfx_password))
        return 0
    except (OSError, SpaDataError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
