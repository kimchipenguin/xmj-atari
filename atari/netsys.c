/* upstream sysdep.c with its socket layer renamed out of the way (net.c
   provides the real names). */
#define set_up_listening_socket unused_set_up_listening_socket
#define accept_new_connection   unused_accept_new_connection
#define connect_to_host         unused_connect_to_host
#define get_line                unused_get_line
#define put_line                unused_put_line
#define close_socket            unused_close_socket
#define ignore_sigpipe          unused_ignore_sigpipe
#include "sysdep.c"
