# 📑 Changelog

Todas as mudanças notáveis neste projeto serão documentadas aqui.  
O formato segue as recomendações do [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

---

## [Unreleased]
- Melhorias na interface gráfica (ícone da bandeja, notificações).
- Logs detalhados de ações de limpeza e suspensão.
- Internacionalização (traduções para outros idiomas).
- Otimizações de desempenho e compatibilidade com diferentes versões do Windows.

---

## [1.0.0] - 2026-10-11
### Added
- Estrutura modularizada em arquivos separados (`trayicon`, `memory`, `process`, `config`, `dialog`, `wndproc`).
- Ícone na bandeja mostrando uso de memória em tempo real.
- Função de limpeza automática da memória quando o uso ultrapassa um limite configurável.
- Função de suspensão temporária do processo que mais consome RAM.
- Configurações persistentes em `config.ini`.
- Diálogo para entrada de valores numéricos (thresholds e intervalos).
- README.md, LICENSE.md e .gitignore configurados para GitHub.

### Changed
- Refatoração completa do código para maior legibilidade e manutenção.
- Separação de responsabilidades em módulos independentes.

### Fixed
- Correções em chamadas de API do Windows para manipulação de processos e memória.
