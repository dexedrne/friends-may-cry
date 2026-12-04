#include <stdio.h>
#include <stdlib.h>
#include "../../fl/runtime/riku_collision.h"

int main(int argc,char **argv){
    if(argc!=3){
        fprintf(stderr,"Usage: %s INPUT.mdlx OUTPUT.mdlx\n",argv[0]);
        return 1;
    }
    FILE *input=fopen(argv[1],"rb");
    if(!input){
        perror(argv[1]);
        return 1;
    }
    long end=fseek(input,0,SEEK_END)==0?ftell(input):-1;
    if(end<=0 || (uintmax_t)end>SIZE_MAX || fseek(input,0,SEEK_SET)){
        fprintf(stderr,"Cannot read model size: %s\n",argv[1]);
        fclose(input);
        return 1;
    }
    size_t size=(size_t)end;
    uint8_t *data=malloc(size);
    int read_ok=data && fread(data,1,size,input)==size;
    fclose(input);
    if(!read_ok){
        fprintf(stderr,"Cannot read model: %s\n",argv[1]);
        free(data);
        return 1;
    }
    int count=arena_normalize_riku_shapes(data,size);
    if(count<0){
        fprintf(stderr,"Invalid Riku collision table: %s\n",argv[1]);
        free(data);
        return 1;
    }
    FILE *output=fopen(argv[2],"wb");
    if(!output){
        perror(argv[2]);
        free(data);
        return 1;
    }
    int write_ok=fwrite(data,1,size,output)==size;
    int closed=fclose(output);
    free(data);
    if(!write_ok || closed){
        fprintf(stderr,"Cannot write model: %s\n",argv[2]);
        return 1;
    }
    printf("%s: normalized %d collision shapes\n",argv[1],count);
    return 0;
}
