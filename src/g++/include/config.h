// config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <string>

extern int cleanAt;
extern int suspendAt;
extern int loopSeconds;

std::wstring GetConfigFilePath();
int GetMemoryLoad();
void LoadSettings();
void SaveSettings();

#endif // CONFIG_H
