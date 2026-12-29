#ifndef PAINEL_GL_H
#define PAINEL_GL_H
void painel_inicializar(void);
void painel_abrir(void);
int painel_aberto(void);
double agora_benchmark_ms(void);
void texto_bitmap(int x, int y, const char *texto);
int benchmark_atalho_contem(int x, int y, int largura_desenho, int altura);
void desenhar_atalho_benchmark(int largura_desenho, int altura);
void passo_benchmark_painel(void);
void desenhar_painel_benchmark(int largura, int altura);
int processar_clique_painel_benchmark(int x, int y);
#endif
