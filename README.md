# 🦇 Castlevania Advance Collection — PSP Edition (v1.0.0)

![Platform](https://shields.io)
![Version](https://shields.io)
![License](https://shields.io)

Uma coletânea nativa feita em **C (PSPSDK)** que reúne a trilogia clássica de **Game Boy Advance** no **PlayStation Portable**, com interface estilo coletânea oficial, sistema de conquistas em tempo real e HUD dinâmico integrado à memória dos jogos.

---

## ⚠️ AVISO IMPORTANTE — PROJETO GRATUITO (NÃO COMPRE!)

> **Este projeto foi desenvolvido 100% de fã para fã, totalmente sem fins lucrativos.**  
> Se você vir qualquer pessoa, loja, perfil ou grupo **vendendo** este port ou cobrando pelo acesso a ele, **DENUNCIE IMEDIATAMENTE!** Este software é gratuito e jamais deve ser comercializado.

---

## 🎮 Jogos Suportados

1. **Castlevania: Circle of the Moon**
2. **Castlevania: Harmony of Dissonance**
3. **Castlevania: Aria of Sorrow**

---

## ⚙️ Núcleo & Arquitetura Técnica

* **Núcleo Emulador:** `libretro/TempGBA-libretro` compilado estaticamente (`STATIC_LINKING=1`) para a arquitetura MIPS Allegrex do PSP.
* **Otimizações de Desempenho & Estabilidade:**
  * Boost automático de clock para **333 MHz** (`scePowerSetClockFrequency(333, 333, 166)`).
  * Caches de tradução JIT calibrados (`4 MB` ROM / `512 KB` RAM) para rodar com folga tanto nos **32 MB do PSP-1000** quanto nos **64 MB dos PSP-2000, 3000 e PSP Go**.
  * Renderização direta de textura na VRAM (`GU_PSM_5551`) com filtro **Nearest Neighbor (`GU_NEAREST`)** em passe único para pixel-art nítido a **60 FPS**.
  * Reamostragem de áudio com filtro passa-baixa para som limpo e sem estalos.

---

## ✨ Adições e Melhorias Exclusivas

* **Menu Carrossel Nativo & Tela Título Animada:** Interface fluida construída diretamente sobre a `sceGu` com trilha sonora de fundo (`BGM`), artes dedicadas e seleção rápida entre os três títulos.
* **Sistema de Troféus em Tempo Real:** Conquistas desbloqueadas ao vivo durante a gameplay lendo o progresso direto da RAM do GBA, com notificação pop-up na tela, data/hora registradas via RTC do PSP (`sceRtc`) e galeria dedicada no menu.
* **HUD Inteligente de Drops (Aria of Sorrow & Circle of the Moon):**
  * **Aria of Sorrow:** Ao derrotar um inimigo cuja alma você ainda não possui, exibe a cor da alma + `???`; após obter a alma, passa a exibir o nome e a quantidade acumulada em tempo real.
  * **Circle of the Moon:** Exibe no canto da tela qual **Carta DSS** o inimigo derrotado pode dropar enquanto você ainda não a obteve.
* **Saves Nativos do Sistema PSP:** Integração com o diálogo oficial de salvamento do console (`sceUtilitySavedata`), além de suporte a Save States.
* **Identidade Visual no XMB:** Ícone (`ICON0.PNG` 144x80) e plano de fundo (`PIC1.PNG` 480x272) oficiais embutidos diretamente no `EBOOT.PBP`.

---

## 🕹️ Controles no PSP

| Botão PSP | Função no Jogo |
| :--- | :--- |
| **Direcional / Analógico** | Movimentação |
| **× (Cruz)** | Botão **A** (Pular) |
| **○ (Círculo)** | Botão **B** (Atacar) |
| **L / R** | Gatilhos **L / R** (Habilidades / Dash) |
| **START / SELECT** | Start / Select (Mapa / Menu do jogo) |
| **△ (Triângulo)** | Abre o Menu Rápido do Port (Save State / Load State / Troféus / Sair) |

---

## 📦 Como Instalar (PSP Real e PPSSPP)

> **Nota sobre Arquivos Proprietários:** Por questões legais, **nenhuma ROM comercial ou BIOS original acompanha este repositório**. Você deve utilizar seus próprios backups legais.

1. Baixe a release mais recente e copie a pasta **`CastlevaniaAdv`** para dentro de:
   ```text
   ms0:/PSP/GAME/CastlevaniaAdv/
   ```
   *(No **PSP Go**, utilize `ef0:/PSP/GAME/CastlevaniaAdv/`).*
2. **Obrigatório — BIOS do GBA:** Baixe a BIOS original do Game Boy Advance (`16 KB`), renomeie exatamente para **`gba_bios.bin`** e coloque dentro da pasta `roms`:
   ```text
   PSP/GAME/CastlevaniaAdv/roms/gba_bios.bin
   ```
   *(A BIOS original é necessária para evitar tela branca após intros de traduções/patches).*
3. Coloque as suas 3 ROMs (`.gba`) dentro da mesma pasta **`PSP/GAME/CastlevaniaAdv/roms/`**.
4. Abra o jogo normalmente pelo menu **Jogo > Memory Stick** no seu PSP (CFW 6.60 / 6.61 PRO, ARK-4, LME ou ME) ou no **PPSSPP**.

---

## 🚧 Status da Versão (v1.0.0)

Esta é a **primeira versão pública estável (`v1.0.0`)**. Embora os três jogos tenham sido testados e estejam jogáveis do início ao fim, **pequenos bugs ainda podem ocorrer** dependendo do modelo do console, firmware ou traduções aplicadas às ROMs. Caso encontre algum problema, abra uma *Issue* detalhando o ocorrido.
