// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <string>
namespace duo {
extern std::atomic<bool> muted;
void update();
void settingsTab();
void reset();
void publish(int id, const unsigned char *data);
void touch(int x,int y,bool down);
bool read(unsigned *out, unsigned &serial);
bool enabled();
#if defined(__linux__) && !defined(__ANDROID__)
void drmPanel(int gameDsi, bool available);
int gameConnector();
bool restartRequested();
enum class PanelFrame { Dashboard, VmuOnly, Keyboard };
bool readPanel(unsigned *out, unsigned &serial, PanelFrame &kind);
#endif
bool showing();
void platform();
void battery(int value, int status=0);
bool nintendo();
void menuControls();
void drawStateStatus();
void gameDim();
bool typing();
void loginField(const char* name,std::string* user,char* password,size_t capacity);
}
