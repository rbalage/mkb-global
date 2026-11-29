# CREDITS / NOTICE

Ez a projekt **GPL-3.0-or-later** licenc alatt áll (lásd `LICENSE`).
Az alábbi projektek nyilvános kutatására és mintáira támaszkodunk. Ahol kódot veszünk át,
azt a fájl fejlécében jelöljük.

## Prior art — virtuális pad (`/dev/hid`)

| Projekt | Szerző | Licenc | Mit adott |
|---|---|---|---|
| **AnyController** | BallerIsLeet | GPL-3.0 | `/dev/hid` ioctl út, `vpad.c`, ugen alapú USB olvasás |
| **PoorDS4 / Ghostcontrol** | a-ddr (StonedModder) | GPL-3.0 | VDA/VDI folyamat, user binding tapasztalatok |
| **Ghostpad** | AssPayload | GPL-3.0 | virtuális pad + input redirection, klog használat |

A `/dev/hid` ioctl-út feltárását a közösség **FGG-XSense** munkájának tulajdonítja.

## Eszközök

| Eszköz | Szerző | Licenc | Mire |
|---|---|---|---|
| **ps5-payload-sdk** | John Törnblom (ps5-payload-dev) | GPL-3.0 | payload build |
| **elfldr** | ps5-payload-dev | GPL-3.0 | payload futtatás (9021) |
| **ftpsrv** | ps5-payload-dev | GPL-3.0 | fájlátvitel |
| **Payload Manager (pldmgr)** | itsPLK | — | payload kezelés |
| **ShadowMount+** | drakmor | — | FPKG mount / backport (nem része a projektnek) |

## Kapcsolódó projekt

| Projekt | Szerző | Licenc | Viszony |
|---|---|---|---|
| **PS5-KBM-Bridge** | coru182 | GPL-3.0 | azonos célú, érettebb projekt; ha kódot vagy profil-adatot veszünk át, itt jelöljük |

Részletes összehasonlítás: `docs/REVIEW-PS5-KBM-BRIDGE.md`.

## Jogi / etikai megjegyzés

- A projekt **saját konzolon, single-player** használatra készül; online/verseny célú
  felhasználás nincs tervben.
- Nem tartalmaz Sony-tulajdonú kódot, kulcsot vagy firmware-t.
- A virtuális pad a konzol saját HID API-ját használja; a rendszerfájlokat nem módosítja.
- Ha bármelyik fenti projekt szerzője kéri, a származtatott részt átnevezzük/eltávolítjuk.
