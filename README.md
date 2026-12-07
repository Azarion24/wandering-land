# Wandering Land

Mroczna gra eksploracyjna 3D napisana w C z użyciem [raylib](https://www.raylib.com). Wędrujesz po pustynnej planecie pełnej wydm, na której stoi ziggurat — pozostałość cywilizacji z poprzedniego cyklu. Możesz porozmawiać z **Waldemarem**, ostatnim świadkiem tamtej zagłady. Jego odpowiedzi generuje na żywo model OpenAI.

## Co jest w środku

- **Proceduralny teren** — wydmy generowane z sumy fal, z kolorowaniem po wysokości, własny shader ze światłem kierunkowym i mgłą.
- **Prawdziwy cykl dnia i nocy** — położenie słońca i faza księżyca liczone dla Wrocławia według aktualnej daty i godziny (z czasem letnim). Nocą zapalają się pochodnie.
- **Dwie postacie NPC:**
  - wędrowiec z klasycznym dialogiem z wyborem odpowiedzi,
  - Waldemar — anomalia energetyczna, z którą piszesz dowolnym tekstem. Pamięta fakty o graczu (np. imię), a kula nad nim zmienia kształt w zależności od emocji w Twoich wiadomościach.
- **Czat z polskimi znakami** — zawijanie tekstu, przewijanie, obsługa UTF-8.

## Jak to działa

```
game.exe (C, raylib) ──HTTP──▶ gpt_server.py (127.0.0.1:8000) ──▶ OpenAI API
```

Gra wysyła wiadomość gracza do lokalnego serwera w Pythonie (`gpt_server.py`). Serwer dokłada prompt postaci, krótką historię rozmowy i pamięć o graczu (`memory.txt`), pyta model i oddaje odpowiedź dopasowaną do fontu gry. Klient HTTP po stronie gry (`gpt_client.c`) korzysta z WinHTTP i działa w osobnym wątku, więc gra nie zacina się w trakcie oczekiwania.

## Pamięć Waldemara

Waldemar ma dwa rodzaje pamięci:

| | Krótkotrwała | Długotrwała |
|---|---|---|
| Co pamięta | ostatnie 8 wymian w rozmowie | fakty o graczu |
| Gdzie | w pamięci serwera | plik `memory.txt` |
| Jak długo | do resetu rozmowy albo zamknięcia gry | między uruchomieniami gry |

**Skąd biorą się fakty.** Nie wyciąga ich AI. Robi to prosty dopasowywacz wzorców w `gpt_server.py` (funkcja `extract_facts`), który szuka w Twoich wiadomościach typowych zwrotów:

| Napiszesz… | W `memory.txt` pojawi się… |
|---|---|
| „mam na imię Mateusz” / „nazywam się…” | `Imie: mateusz` |
| „mieszkam we Wrocławiu” | `Miejsce: wroclawiu` |
| „jestem zmęczony” | `Jestem: zmeczony` |
| „pracuję jako programista” | `Zawod: programista` |
| „lubię siłownię” / „nie lubię…” | `Lubi: silownie` / `Nie lubi: …` |
| „wolę…”, „zawsze…”, „zwykle…” | `Woli: …`, `Zawsze: …`, `Zwykle: …` |
| „moim celem jest…” | `Cel: …` |

Fakty zapisywane są bez polskich znaków, małymi literami. Pojedynczy fakt ma najwyżej 120 znaków.

**Nadpisywanie.** Imię, miejsce, zawód, „jestem” i cel mogą mieć tylko jedną wartość, więc nowa informacja zastępuje starą. Pozostałe fakty (np. kilka rzeczy, które lubisz) się sumują, a duplikaty są pomijane.

**Jak Waldemar z niej korzysta.** Przy każdej wiadomości serwer dokleja do zapytania całą pamięć długotrwałą i ostatnie wymiany. Dzięki temu Waldemar może nawiązać do tego, co powiedziałeś wcześniej, nawet po ponownym uruchomieniu gry.

**Prywatność.** `memory.txt` leży tylko na Twoim dysku i jest w `.gitignore`. Pamiętaj jednak, że jego zawartość jest wysyłana do OpenAI razem z każdą wiadomością.

**Reset.** Żeby Waldemar o Tobie zapomniał, usuń plik `memory.txt`.

## Wymagania

Na razie tylko **Windows**.

- [MSYS2](https://www.msys2.org) z kompilatorem, make i raylib (w terminalu *MSYS2 UCRT64*):
  ```bash
  pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-raylib
  ```
  i `C:\msys64\ucrt64\bin` dodane do zmiennej `PATH`
- [CMake](https://cmake.org) 3.20+
- Python 3 z biblioteką OpenAI:
  ```bash
  pip install -r requirements.txt
  ```
- Klucz API OpenAI — opcjonalny, potrzebny tylko do rozmowy z Waldemarem

## Uruchomienie

```bat
run.bat
```

Skrypt buduje grę, uruchamia w tle serwer GPT, startuje grę, a po jej zamknięciu wyłącza serwer.

Klucz API możesz podać na dwa sposoby:

1. skopiuj `.env.example` jako `.env` i wpisz w nim `OPENAI_API_KEY`, albo
2. wklej klucz na ekranie startowym, gdy gra o niego zapyta.

Plik `.env` jest w `.gitignore`, więc klucz nie trafi do repozytorium.

**Dźwięki** nie są częścią repozytorium. Szczegóły w [assets/audio/README.md](assets/audio/README.md). Bez nich gra działa, tylko po cichu.

## Sterowanie

| Klawisz | Akcja |
|---|---|
| `W` `A` `S` `D` + mysz | chodzenie i rozglądanie się |
| `Spacja` | skok |
| `E` | rozmowa z pobliską postacią |
| `↑` `↓` / `1`–`5` + `Enter` | wybór odpowiedzi w dialogu |
| `Enter` | wysłanie wiadomości do Waldemara |
| `PgUp` `PgDn` / `↑` `↓` | przewijanie czatu |
| `Esc` / `0` | zamknięcie dialogu |
| `Esc` | wyjście z gry |

## Struktura

```
main.c          # cała gra: teren, renderowanie, kamera, NPC, dialogi, UI
gpt_client.c/h  # nieblokujący klient HTTP (WinHTTP) do serwera GPT
gpt_server.py   # lokalny serwer: prompt postaci, historia, pamięć, OpenAI
run.bat         # build + uruchomienie gry razem z serwerem
assets/audio/   # tu wrzuć pliki .ogg (patrz README w folderze)
```

## Licencja

Kod: [MIT](LICENSE).
