# M08

Sampler de bateria com 16 pads, 9 kits de fábrica e configuração automática de controladora.
Formatos: **VST3** (Windows e Mac), **AU** (Mac) e **aplicativo standalone**.

![M08](docs/m08.png)

## Baixar e instalar

1. Abra a aba **Releases** deste repositório (ou **Actions → último build → Artifacts**).
2. **Windows:** baixe `M08-x.x.x-Windows-Instalador.exe` e execute.
   Se aparecer "O Windows protegeu o computador", clique em **Mais informações → Executar assim mesmo**.
3. **Mac:** baixe `M08-x.x.x-macOS-Instalador.pkg`, clique com o **botão direito → Abrir** (só na primeira vez).
4. Abra sua DAW, procure **M08** na lista de instrumentos. Se não aparecer, mande a DAW procurar plugins de novo.

## Kits de fábrica

| Kit | Caráter |
|---|---|
| RAP | clássico, kick com punch e snare seca |
| TRAP | 808 longo saturado, hats brilhantes |
| G-FUNK | synth bass, cowbell, tamborim, groove West Coast |
| BOOMBAP | 12-bit / 26 kHz, poeira de vinil |
| FUNK | ghost notes, congas, cowbell |
| RNB | kit suave, rim, snap, 808 redondo |
| DRILL | 808 slide, snare aguda, hats rápidos |
| LO-FI | 10-bit, filtro de fita e chiado |
| EFEITOS | impact, riser, sub drop, sirene, air horn, scratch, laser… |

- **Banco A:** os 16 sons do kit (bateria completa + graves).
- **Banco B:** o grave do kit tocado cromaticamente nos 16 pads (para fazer linhas de 808).
- Todos os sons são sintetizados pelo próprio M08 (sem samples de terceiros).
- Arraste qualquer WAV/AIFF/FLAC/MP3 para um pad para trocar o som. **RESTAURAR** volta ao som de fábrica.

## Controladora (Waldman Nitrogen 16 e outras)

- Vem pré-mapeado no padrão MPC: **notas 36–51** (banco A) e **52–67** (banco B).
- **SCAN**: configuração guiada em ~1 minuto. O display pede, em ordem:
  1. bater nos 16 pads,
  2. trocar a controladora para o banco 2 e bater nos 16 pads,
  3. girar os 5 knobs (Volume, Pitch, Decay, Pan, Tone do pad selecionado),
  4. mover os 8 faders (Kick, Caixa, Hats, 808, Perc, Tons, Pratos, Master),
  5. apertar 4 botões (Kit anterior, Próximo kit, Banco A, Banco B).

  **PULAR** pula a etapa atual; **SAIR** termina. O mapa fica salvo para todos os projetos.
- Botão direito em qualquer knob, fader ou pad: **Aprender MIDI** individual.
- Botão direito no SCAN: aprender botões e restaurar o mapa padrão.
- Encoders infinitos (relativos) são detectados automaticamente.
- *Program Change* 0–8 troca de kit.
- No aplicativo standalone, o M08 abre todas as entradas MIDI e mostra **NITROGEN 16** quando ela está conectada.

## Compilar (desenvolvedores)

Requer CMake 3.22+ e um compilador C++17. O JUCE é baixado automaticamente.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release
```

Os instaladores são gerados automaticamente pelo GitHub Actions (`.github/workflows/build.yml`).
Para publicar uma versão, crie uma tag, por exemplo `v1.0.0`.

---

www.greenviewrecords.com.br
© 2026 Todos os direitos reservados em nome de Green View.

Fontes Inter e JetBrains Mono: SIL Open Font License (ver `resources/fonts`).
