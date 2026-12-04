#include <stdio.h>
main(){FILE*f=fopen("FW.TXT","w");if(f){fprintf(f,"WRITE-OK\n");fclose(f);}else{fprintf(stderr,"NOPE\n");}return 0;}
