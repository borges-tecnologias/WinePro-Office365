#!/usr/bin/env python3
"""Checks the update logic of winebottle-gui, without network or root.

Usage: test-update.py
"""
import hashlib
import importlib.machinery
import importlib.util
import io
import json
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
loader = importlib.machinery.SourceFileLoader("gui", str(Path(__file__).with_name("winebottle-gui")))
gui = importlib.util.module_from_spec(importlib.util.spec_from_loader("gui", loader))
sys.modules["gui"] = gui
loader.exec_module(gui)

PACKAGE = b"package" * 400000
SHA = hashlib.sha256(PACKAGE).hexdigest()
URL = "https://example.invalid/wine_amd64.deb"
gui.VERSION = "1.0-build-026"


class Reply(io.BytesIO):
    headers = {"Content-Length": str(len(PACKAGE))}


def published(tag, digest=f"sha256:{SHA}", name="wine_amd64.deb"):
    data = {"tag_name": tag, "assets": [
        {"name": "notes.txt", "digest": digest, "browser_download_url": "https://example.invalid/n"},
        {"name": name, "digest": digest, "browser_download_url": URL}]}
    gui.open_url = lambda _url: Reply(json.dumps(data).encode())
    return gui.published_version()


def fails(func, *args):
    try:
        func(*args)
    except ValueError:
        return True
    return False


assert fails(gui.open_url, "http://example.invalid/")

new = published("v1.0-build-027")
assert (new.version, new.url, new.sha256, new.installable) == ("1.0-build-027", URL, SHA, True)
assert published("v1.0-build-100").installable
assert published("v1.1-build-001").installable
assert not published("v1.0-build-026").installable
assert not published("v1.0-build-025").installable
assert not published("v1.0-build-027", digest=None).installable
assert not published("v1.0-build-027", name="wine_arm64.deb").installable
assert fails(published, "<b>x</b>")

assert "a mesma versão que está no GitHub" in gui.version_message("1.0-build-026")
message = gui.version_message("1.0-build-027")
assert "1.0-build-026" in message and "1.0-build-027" in message

gui.open_url = lambda _url: Reply(PACKAGE)
with tempfile.TemporaryDirectory() as tmp:
    path, parts = Path(tmp) / "new" / "update.deb", []
    gui.download(new, path, parts.append)
    assert path.read_bytes() == PACKAGE and parts[-1] == 1.0
    new.sha256 = "0" * 64
    assert fails(gui.download, new, path, parts.append)

print("ok")
