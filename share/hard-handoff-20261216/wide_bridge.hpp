#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <errno.h>
#include <sys/time.h>
static SQInteger wide_decision(HSQUIRRELVM vm){
    static int fd=-1;
    if(fd<0){
        const char *path=getenv("AE_INFER_SOCKET");
        sockaddr_un peer={};peer.sun_family=AF_UNIX;
        if(!path || strlen(path)>=sizeof(peer.sun_path))return sq_throwerror(vm,"missing private inference socket");
        memcpy(peer.sun_path,path,strlen(path)+1);
        fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);
        if(fd<0 || connect(fd,(sockaddr*)&peer,sizeof(peer)))return sq_throwerror(vm,"inference connection failed");
        timeval limit={15,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&limit,sizeof limit);
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&limit,sizeof limit);
    }
    struct Packet {int32_t header[4]; float value[96];} req={};
    static_assert(sizeof(req)==400,"packet");
    if(sq_gettop(vm)!=6 || sq_gettype(vm,6)!=OT_ARRAY || sq_getsize(vm,6)!=96)
        return sq_throwerror(vm,"expected 96 additional features");
    for(int i=0;i<4;i++){
        SQInteger n;
        if(SQ_FAILED(sq_getinteger(vm,2+i,&n)))return sq_throwerror(vm,"bad inference key");
        req.header[i]=n;
    }
    for(int i=0;i<96;i++){
        SQFloat x;
        sq_pushinteger(vm,i);
        if(SQ_FAILED(sq_get(vm,6)) || SQ_FAILED(sq_getfloat(vm,-1,&x)))return sq_throwerror(vm,"bad observation");
        sq_pop(vm,1);
        req.value[i]=x;
    }
    int32_t choice=-1;
    if(send(fd,&req,sizeof(req),MSG_NOSIGNAL)!=sizeof(req) || recv(fd,&choice,4,0)!=4 ||
       choice<0 || choice>=6 || !(req.header[2]&(1<<choice)))return sq_throwerror(vm,"invalid network response");
    sq_pushinteger(vm,choice);
    return 1;
}
