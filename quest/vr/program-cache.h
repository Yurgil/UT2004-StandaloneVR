// Included in GL4ES fpe_cache.c. Persist only driver-generated fixed-function
// programs in Android's private cache. The game packages are never written here.
// Every new code path needs a distinct bit in the serialized state (such as
// utVariableLight), or a directory version bump in GameActivity.
extern const char* utProgramDirectory(void);
extern void utProgramEvent(int hit,int bytes);

static int utProgramPath(const fpe_state_t* state,char* path,size_t capacity){
    const char* directory=utProgramDirectory();
    if(!directory || state->vertex_prg_enable || state->fragment_prg_enable ||
       state->vertex_prg_id || state->fragment_prg_id || !hardext.prgbin_n)return 0;
    // A short filename is enough. The full state is checked separately on read.
    unsigned long long key=14695981039346656037ULL;
    const unsigned char* data=(const unsigned char*)state;
    for(size_t i=0;i<sizeof(*state);++i)key=(key^data[i])*1099511628211ULL;
    int n=snprintf(path,capacity,"%s/%016llx.bin",directory,key);
    return n>0 && (size_t)n<capacity;
}

static int utLoadProgram(GLuint program,const fpe_state_t* state){
    char path[512];
    if(!utProgramPath(state,path,sizeof(path)))return 0;
    FILE* file=fopen(path,"rb");
    if(!file)return 0;
    fpe_state_t saved;
    GLenum format=0;
    int size=0,ok=0;
    if(fread(&saved,sizeof(saved),1,file)==1 && !memcmp(&saved,state,sizeof(saved)) &&
       fread(&format,sizeof(format),1,file)==1 && fread(&size,sizeof(size),1,file)==1 &&
       size>0 && size<=2*1024*1024){
        void* bytes=malloc(size);
        if(bytes && fread(bytes,1,size,file)==(size_t)size && fgetc(file)==EOF)
            ok=gl4es_useProgramBinary(program,size,format,bytes);
        free(bytes);
    }
    fclose(file);
    if(ok)utProgramEvent(1,size);
    return ok; // A cache miss or rejected binary goes through the normal compiler.
}

static void utStoreProgram(GLuint program,const fpe_state_t* state){
    char path[512],temp[520];
    if(!utProgramPath(state,path,sizeof(path)))return;
    GLenum format=0;
    int size=0;
    void* bytes=NULL;
    if(gl4es_getProgramBinary(program,&size,&format,&bytes) && bytes && size>0 && size<=2*1024*1024){
        snprintf(temp,sizeof(temp),"%s.tmp",path);
        FILE* file=fopen(temp,"wb");
        if(file){
            int done=fwrite(state,sizeof(*state),1,file)==1 &&
                     fwrite(&format,sizeof(format),1,file)==1 &&
                     fwrite(&size,sizeof(size),1,file)==1 &&
                     fwrite(bytes,1,size,file)==(size_t)size;
            if(fclose(file)==0 && done && rename(temp,path)==0)utProgramEvent(0,size);
            else remove(temp);
        }
    }
    free(bytes);
}
