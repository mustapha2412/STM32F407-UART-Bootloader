// web.h - web server (port 80): the browser interface.

#ifndef WEB_H
#define WEB_H

void web_init(void);          // declare the routes, start the server
void web_handle(void);        // call often from loop(): answers waiting requests

// Command clicked on the page (same letters as the keyboard), 0 if none.
// Reading it clears it.
char web_take_command(void);

#endif