# slickOS

Playbook AME Wizard (`.apbx`) + **slick tweaking utility** focados em **jogos competitivos**: baixa latência, consistência de *1% / 0.2% lows* e estabilidade sem quebrar dependências ou anti-cheats.

## Compatibilidade
- **Windows 10:** 22H2 (build `19045`)
- **Windows 11:** 22H2 (`22621`), 23H2 (`22631`), 24H2 (`26100`), 25H2 (`26200`) e builds futuras

## Estrutura do Projeto
- `playbook/` — Arquivos-fonte do `slickOS.apbx` para o AME Wizard
  - `playbook.conf` — Metadados, builds suportadas e páginas de opções do Wizard
  - `Configuration/main.yml` — Orquestrador de tarefas
  - `Configuration/Tasks/` — Módulos YAML separados por responsabilidade
  - `Executables/` — Scripts PowerShell auxiliares e (futuramente) o instalador do tweaker
- `tweaker/` — Código-fonte do **slick tweaking utility**
- `build-apbx.ps1` — Script para empacotar `playbook/` em `dist/slickOS.apbx`

## Como gerar o `.apbx`
1. Tenha o **7-Zip** instalado (`C:\Program Files\7-Zip\7z.exe`).
2. Execute no PowerShell dentro desta pasta:
   ```powershell
   .\build-apbx.ps1
   ```
3. O arquivo `dist\slickOS.apbx` será gerado já criptografado com a senha padrão do AME Wizard (`malte`).

## Aviso de Testes
Sempre valide novas alterações em uma **Máquina Virtual** (VMware, Hyper-V ou VirtualBox) com *snapshot* de uma ISO limpa da Microsoft antes de aplicar na máquina principal.
