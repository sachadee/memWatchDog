# 🧹 memWatchDog. Mem Cleaner & Process Freezer

![Live Monitor](https://i.ibb.co/993QMwZV/logo.jpg)

## The watchdog of your memory


[![Build Status](https://img.shields.io/badge/build-passing-brightgreen)](#)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows-lightgrey.svg)](#)
[![C++](https://img.shields.io/badge/language-C++-orange.svg)](#)
[![JS](https://img.shields.io/badge/language-JS_HTML_CSS-yellow.svg)](#)
[![GitHub release](https://img.shields.io/github/v/release/SachaDee/memWatchDog?color=blue&label=latest%20release)](https://github.com/SachaDee/memWatchDog/releases/latest)

A Windows utility that monitors memory usage in real time, clears resource-heavy processes, and can temporarily suspend the process consuming the most RAM to prevent system freezes. Usefull for low ram system!!!

Developed by  **SachaDee - 2026**.

---

## ✨ Funcionality

- 📊 Displays a tray icon with a memory usage indicator.
- 🧹 Automatic memory cleanup when usage exceeds a configurable limit.
- ❄️ Temporary suspension of the process consuming the most RAM (with automatic restoration).
- 💾 Persistent settings in `config.ini` file.
- 🔔 Push notifications regarding cleanup or suspension actions.
- ⚙️ Simple interface via the tray context menu.
---

## 📂 Project structure

The code was not modularized em headers and source files (todo). Its just 1 file:

    root/
    ├── src/
    │   ├── vs
    │   │   ├── memWatchDog.sln
    │   │   ├── memWatchDog    
    │   │   │    ├── memWatchDog.cpp (visual studio version)
    │   │   │    ├── memWatchDog.vcxproj.user
    │   │   │    ├── memWatchDog.vcxproj
    │   │   │    ├── memWatchDog.user
    │   │   │    ├── memWatchDog.filters              
    │   ├── g++   
    │   │   ├── memWatchDog.cpp (g++ version)
    │   │   │    ├── include
    │	│   │    │    ├── config.cpp
    │	│   │    │    ├── config.h
    │	│   │    │    ├── utils.cpp
    │	│   │    │    ├── utils.h
    │	│   │    │    ├── processWin.cpp
    │	│   │    │    ├── processWin.h
    ├── memWatchDog/ (full running Structure)
    │   ├── memWatchDog_G++.exe
    │   ├── memWatchDog_VS.exe
    │   ├── visDashboard.hta
    │   ├── configuracoes.hta
    │   ├── config.ini
    -   -   -             
---

## ⚙️ Build Options

### 🔹 Visual Studio (MSVC)
1. Open the solution (**memWatchDog.sln**) in Visual Studio.
2. Select **Debug x86** 
3. Compile the solution.

### 🔹 g++ (MinGW ou Linux)
if you like to compile with g++ (my Case):

    g++ -s -O2 main.cpp include/processWin.cpp include/config.cpp include/utils.cpp memWatchDog.res -o ../../memWatchDog/memWatchDog.exe -DUNICODE -D_UNICODE -mwindows -municode -lpsapi -lshlwapi -luser32 -ladvapi32

**If you don't want to compile:** there is a full working structure in the **memWatchDog** directory, just download the test path and run **memWatchDog.exe**
## 🖥️ Use
1. Execute **memWatchDog.exe**.

2. The icon will appear in the system tray.

3. Right-click to access the Tray Menu:

   . **How to Use** → Small help about the options.
	
	. **Live Monitor** → open the live Monitor*.
	
	. **Set Clean Threshold** → Sets the RAM usage limit to trigger automatic cleaning.  When the RAM use reaches this percentage, the app will free up memory in the background.

	. **Set Loop Interval** → Adjusts how often the application checks the RAM status and
updates the taskbar icon information.

	. **Enable Suspend Threshold** → An extreme safety measure. If memory usage reaches this level, the system's heaviest process (e.g., browser) will be minimized and temporarily frozen to prevent Windows from freezing completely. It automatically unfreezes when memory usage drops.
[Set to 0 to disable this function]

	. **About** → App Info.

	. **Exit** → Stop the App.

*Live Monitor:

![Live Monitor](https://i.ibb.co/VWDzv9rC/mem.gif)

## 📜 Licence
This project is distributed under the MIT license.
Feel free to use, modify, and share.

👨‍💻 Designed and coded by:
SachaDe - 2026  
📧 Email: sachadehe@gmail.com
Inspired by  Sysinternals and wmc.

## 🤝 Contributing

Contributions are very welcome! If you would like to help improve **memWatchDog & Process Freezer**, please follow these guidelines:

1. **Fork** this repositery.

2.   Create a new branch for your feature or fix:

    git checkout -b minha-feature

   
4. Make your change and commit: 

       git commit -m "Adicionei nova funcionalidade X"

5. Send to your fork:

       git push origin minha-feature

6. Open a Pull Request clearly describing:

   . The problem resolved or the functionality added.

   . How to test your change.

   . Any expected impact on the rest of the code


### 📝 Best practices

 - Keep the code modular (each feature in its own .cpp and .h files).
   
      
 - Use clear and consistent variable and function names.

   
      

 - Document significant changes in README.md..

   
      

 - Test your changes on different versions of Windows (whenever   
   possible).

   
     

 - Avoid including binary or temporary files — .gitignore is   
   already configured for this.

## 📌 Contribution suggestions

Here are some ideas and goals for future versions of **memWatchDog & Process Freezer**:
- [ ] **Enhanced graphical interface**
  - More informative tray icons
  - Richer visual notifications (toast notifications)

- [ ] **Detailed logs**
  - Record of cleanup and suspension actions
  - Log export to `.txt` or `.csv` file

- [ ] **Advanced settings**
  - Different thresholds for different process types
  - Option to ignore critical system processes

- [ ] **Internationalization**
  - Translations into languages ​​other than Portuguese/English
  - Support for multiple date/time formats

- [ ] **Optimization**
  - More efficient algorithms for detecting resource-intensive processes
  - Reduced CPU usage by the utility itself**strong text**

- [ ] **Compatibility**
  - Testing on various Windows versions (10, 11, Server)
  - Adjustments for restricted corporate environments

- [ ] **Extra features**
  - “Auto-freeze” mode to suspend multiple resource-intensive processes
  - Statistics panel showing memory usage history







