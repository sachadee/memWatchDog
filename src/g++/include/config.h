// config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <string>

// Declaração das variáveis de configuração (o 'extern' diz ao compilador que elas existem no .cpp)
extern int cleanAt;
extern int suspendAt;
extern int loopSeconds;

// Protótipos das funções
std::wstring GetConfigFilePath();
int GetMemoryLoad();
void LoadSettings();
void SaveSettings();

#endif // CONFIG_H
