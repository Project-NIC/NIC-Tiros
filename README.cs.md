<div align="center">

<img src="pictures/NIC-Tiros.jpg" width="600" alt="Tiros"/>

☆ N.I.C. ☆

# NIC-Tiros

[English](README.md) · **Čeština** · [Русский](README.ru.md)

**Letový zapisovač, který se zase najde** — malá jednotka, která zaznamená, čím prochází model
rakety nebo model letadla, posílá z toho živý náhled, dokud může, a potom hlásí, kde je, dokud ji
někdo nenajde. Postavená z běžných součástek, za zlomek ceny, za kterou se takové lokátory
prodávají.

[![License: MIT](https://img.shields.io/badge/License-MIT-red.svg)](https://opensource.org/licenses/MIT)
[![License: CERN-OHL-P v2](https://img.shields.io/badge/License-CERN--OHL--P%20v2-red.svg)](https://ohwr.org/cern_ohl_p_v2.txt)
![Version: 0.9 — concept](https://img.shields.io/badge/version-0.9%20concept-blue.svg)

</div>

> ⚠️ **Koncept 0.9:** návrh je dotažený do podrobností — rámce rádia, nastavení, boot log, stavy
> firmwaru, Hamova stránka i jeho vlastní deska — antény jsou vybrané, konektor zůstává otevřený až
> do krabičky; firmware je napsaný, otestovaný na počítači a sestavený pro desky, včetně aktualizace
> jednotky přes SMP, a čeká na desky, na kterých poběží. Nakreslené desky přijdou po verzi 0.9.

## Co to je

**Co dělá.** Jednotka, která do své paměti zaznamenává, čím prochází — zrychlení, otáčení,
magnetické pole, tlak, teplotu a vlhkost vzduchu —, posílá z toho živý náhled, dokud může, a potom
hlásí, kde je, dokud ji někdo nenajde.

**Pro koho.** Pro modeláře raket a letadel, kteří chtějí vědět, co jejich raketa nebo letadlo
dělaly, a potom je najít.

**Jak poznáme, že funguje.**
- Po letu je celý záznam v paměti a dá se z něj přečíst vrchol letu rakety.
- Co se během letu odeslalo, dorazilo na zem, a ztracený kus ničemu neuškodil, protože paměť drží
  všechno.
- Jednotka se najde podle polohy, kterou hlásí.

**Co to není.** Nic neřídí: měří a hlásí. Není to žádné navádění. Není to meteostanice.

## Části

| jednotka | pro | čím se liší |
|---|---|---|
| **Baker** | model rakety, trup 20–40 mm | krátká; paměť připájená vedle procesoru; článek 10440 LiFePO4 |
| **Able** | model letadla, dron, cokoli, co letí dlouho | karta microSD; větší článek |
| **Ham** | země | přijímá obě přes LoRa, ukazuje je na počítači nebo v prohlížeči telefonu a dovede vás ke ztracené jednotce |

<p align="center"><img src="pictures/Able.jpg" width="400" alt="Able"/>
<img src="pictures/Baker.jpg" width="400" alt="Baker"/></p>

Baker a Able jsou tentýž nápad — **úzká deska, anténa GNSS z jednoho konce, drát LoRa z druhého,
utěsněný konektor na konci nebo na boku, článek na konektoru** — jedna konstrukce,
**Goddard**, a jeden firmware, **Hamilton**. Jejich pouzdra, **Mercury** a **Gemini**, jsou
doporučení pro stavitele, ne nakreslená krabička: doutník, plechovka, cokoli, na co má model místo.

## Jak to funguje

Každý senzor běží na vlastních hodinách a filtruje se na jednu společnou mřížku; celý záznam se
zapisuje v plné rychlosti do vlastní paměti jednotky, ve formátu **MUF**
([`MUF.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/MUF.md)), formátu záznamu Project-NIC —
bloky o velikosti sektoru, každý se svým CRC, každý proud a hodnota popsané v hlavě souboru; profil
Tirose v [`RECORD.md`](RECORD.md). Rádio nese za letu živý náhled a po přistání poslední dobrou
polohu — pomalu a odolně —, dokud se jednotka nenajde. Dva kanály na 868 MHz: ten s malým výkonem,
bez omezení střídy, pro všechno na letišti; ten s 500 mW pro maják a pro živý náhled mimo dosah toho
prvního — Ham slyší oba najednou. Jednotka se připraví přes rádio a sama najde svůj start, vrchol a
přistání; každý práh je nastavení a celá tabulka nastavení se jí posílá najednou, jen zblízka nebo
po kabelu. Rámce, které velí, jsou podepsané klíčem sady, daným po kabelu a nikdy neposlaným
vzduchem. Každá jednotka si drží záznam svých posledních 64 startů, takže jednotka, která
nenastartuje, řekne proč. **Jak ji najít:** poslední fix vás přivede blízko a Hamův prut — jeho
vlastní minimum, nebo vaše tělo jako stín — vás dovede posledních pár metrů, hon na lišku. Záznam
odchází přes USB, jako disk.

## Kde co najít

Stránky jsou anglicky.

| stránka | co |
|---|---|
| [`STATUS.md`](STATUS.md) | co je uzavřené, co otevřené, co řekne až postavený kus |
| [`COMPATIBILITY.md`](COMPATIBILITY.md) | co běží na kterém systému a v kterém prohlížeči, od které verze a proč jinde ne |
| [`REQUIREMENTS.md`](REQUIREMENTS.md) | co se měří, rozsahy, rádio, napájení, prostředí |
| [`PRINCIPLE.md`](PRINCIPLE.md), [`calc/`](calc/) | bloky, spojení a stavy jednotky; fyzika a výpočty jako skripty, jejich výsledky v `calc/out/` |
| [`PARTS.md`](PARTS.md) | součástky proti požadavkům, které plní |
| [`PINS.md`](PINS.md) | piny procesoru, pro kreslení desky |
| [`BOARD.md`](BOARD.md) | deska: každá součástka, pin, net a hodnota a její rozpiska, pro její kreslení |
| [`MUF.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/MUF.md), [`RECORD.md`](RECORD.md) | formát záznamu a profil Tirose v něm |
| [`hamilton/`](hamilton/README.md) | stavy firmwaru a co jednotku mezi nimi posouvá; ovladače, logika jednotky a projekt pro Zephyr ([`FIRMWARE.md`](hamilton/FIRMWARE.md), `make test`) |
| [`SETTINGS.md`](SETTINGS.md) | každé nastavení, jeho výchozí hodnota a rozsah |
| [`RADIO.md`](RADIO.md) | kanály, rámce a klíč rádia, bajt po bajtu |
| [`BOOTLOG.md`](BOOTLOG.md) | záznam posledních startů |
| [`firmware/`](firmware/README.md) | jádro Hamiltonu v čistém C, otestované na počítači: rámce, nastavení, stavy, záznam (`make test`) |
| [`ham/`](ham/README.md), [`ham/mockup.html`](ham/mockup.html) | Ham, přijímač: co dělá a jeho stránka, stránka na proklikání; jeho jádro, stránka, projekt pro Zephyr ([`FIRMWARE.md`](ham/FIRMWARE.md), `make test`) a jeho deska ([`BOARD.md`](ham/BOARD.md)) |
| [`OPTIONS.md`](OPTIONS.md) | strom toho, co bylo vybrané a co dalšího se vážilo |
| [`WHY.md`](WHY.md) | co se vzalo a potom opustilo, a proč |
| [`NAMES.md`](NAMES.md) | jména a odkud pocházejí |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | jak přichází změna |
| [`tools/check.py`](tools/check.py) | kontrola souladu: bajtové tabulky, nastavení, výpočty a odkazy si odpovídají; spouští se při každé změně |

## Co je otevřené

Co je uzavřené, co otevřené a co řekne až postavený kus, je v [`STATUS.md`](STATUS.md). Žádná deska
není nakreslená a na hardwaru nic neběželo; nakreslené desky přijdou po verzi 0.9. Co není známé, je
ve stránkách označené **open**, a součástka, jejíž list ještě není přečtený, **to read**.

Software pod licencí MIT, viz [LICENSE](LICENSE); návrh hardwaru, stránky a obrázky pod CERN-OHL-P
v2, viz [LICENSE-HW](LICENSE-HW).

## Poděkování

AI asistentovi Claude (Anthropic) za velkou pomoc s tímto projektem.

Vive la résistance ! ✊
