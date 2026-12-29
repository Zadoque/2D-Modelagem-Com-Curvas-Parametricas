# Contribuições

1. Registre uma sequência mínima de controles, família, fechamento e resultado esperado.
2. Adicione um teste que reproduza a falha. Registre o executável e as dependências em [run_tests.sh](tests/run_tests.sh).
3. Mantenha a matemática independente de OpenGL. Em mudanças de topologia, cubra curva aberta, costura periódica e falha sem alteração parcial.
4. Execute `make test` e `git diff --check`. Para interface, siga o [roteiro gráfico](docs/testes.md).
5. Documente mudanças de API, resultados obtidos e verificações pendentes no PR. Separe alterações de formatação de mudanças funcionais.

O alvo `make format` modifica os fontes. Confira o diff antes de incluí-lo.
