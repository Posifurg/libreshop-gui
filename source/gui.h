#ifndef GUI_H
#define GUI_H

extern char* guierror;
int load_gui();
void start_gui(json_t* config, char* user_agent);
void clean_gui();

#endif
