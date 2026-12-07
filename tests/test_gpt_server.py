import json
import threading
import urllib.error
import urllib.request
from http.server import ThreadingHTTPServer

import pytest

import gpt_server


@pytest.fixture
def memory_file(tmp_path, monkeypatch):
    path = tmp_path / "memory.txt"
    monkeypatch.setattr(gpt_server, "MEMORY_PATH", str(path))
    monkeypatch.setattr(gpt_server, "LOG_PATH", str(tmp_path / "gpt_server.log"))
    return path


@pytest.mark.parametrize("text, facts", [
    ("Mam na imię Mateusz", ["Imie: mateusz"]),
    ("nazywam się Ola", ["Imie: ola"]),
    ("mieszkam we Wrocławiu", ["Miejsce: wroclawiu"]),
    ("pracuję jako programista", ["Zawod: programista"]),
    ("lubię siłownię", ["Lubi: silownie"]),
    ("nie lubię piasku", ["Nie lubi: piasku"]),
    ("Nie lubię herbaty, ale lubię kawę", ["Lubi: kawe", "Nie lubi: herbaty"]),
    ("moim celem jest przetrwać", ["Cel: przetrwac"]),
    ("co to za miejsce?", []),
])
def test_extract_facts(text, facts):
    assert gpt_server.extract_facts(text) == facts


def test_exclusive_facts_are_overwritten():
    lines = gpt_server.add_memory_facts(["Imie: adam", "Lubi: kawe"], ["Imie: mateusz"])
    assert lines == ["Lubi: kawe", "Imie: mateusz"]


def test_other_facts_accumulate_without_duplicates():
    lines = gpt_server.add_memory_facts(["Lubi: kawe"], ["Lubi: silownie", "lubi: KAWE"])
    assert lines == ["Lubi: kawe", "Lubi: silownie"]


def test_long_facts_are_truncated():
    (fact,) = gpt_server.add_memory_facts([], ["Cel: " + "x" * 200])
    assert len(fact) == 120


def test_memory_round_trip(memory_file):
    gpt_server.save_memory(["Imie: mateusz", "Lubi: silownie"])
    assert gpt_server.load_memory() == ["Imie: mateusz", "Lubi: silownie"]


def test_load_memory_missing_file(memory_file):
    assert gpt_server.load_memory() == []


def test_build_input_includes_memory_and_history(memory_file, monkeypatch):
    gpt_server.save_memory(["Imie: mateusz"])
    monkeypatch.setattr(gpt_server, "history", [("user", "czesc"), ("assistant", "...")])
    prompt = gpt_server.build_input("kim jestes?")
    assert prompt == "PAMIEC:\n- Imie: mateusz\n\nOSTATNIE:\nU: czesc\nW: ...\n\nU: kim jestes?"


def test_to_game_text_keeps_polish_letters_and_maps_typography():
    assert gpt_server._to_game_text("„Żółć” — koniec…✨") == '"Żółć" - koniec...'


@pytest.fixture
def server(memory_file, monkeypatch):
    monkeypatch.delenv("OPENAI_API_KEY", raising=False)
    httpd = ThreadingHTTPServer(("127.0.0.1", 0), gpt_server.Handler)
    thread = threading.Thread(target=httpd.serve_forever, daemon=True)
    thread.start()
    yield f"http://127.0.0.1:{httpd.server_address[1]}"
    httpd.shutdown()
    httpd.server_close()


def request(url, payload=None):
    data = None if payload is None else json.dumps(payload).encode("utf-8")
    try:
        with urllib.request.urlopen(url, data=data, timeout=5) as resp:
            return resp.status, resp.read().decode("utf-8")
    except urllib.error.HTTPError as err:
        return err.code, err.read().decode("utf-8")


def test_health(server):
    assert request(server + "/health") == (200, "ok")


def test_chat_without_api_key_asks_for_one(server):
    assert request(server + "/chat", {"text": "czesc"}) == (401, "error: missing api_key")


def test_chat_rejects_empty_text(server):
    assert request(server + "/chat", {"text": "  "}) == (400, "empty text")


def test_reset_clears_history(server, monkeypatch):
    monkeypatch.setattr(gpt_server, "history", [("user", "czesc")])
    assert request(server + "/reset", {}) == (200, "ok")
    assert gpt_server.history == []
