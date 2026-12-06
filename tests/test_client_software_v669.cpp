#include "ClientSoftware.h"
#include "NativeHttpClient.h"
#include <cassert>
#include <iostream>
using namespace dvbstreamer5::client_software;
int main(){
    assert(http("VLC/3.0.21")=="VLC");
    assert(http("Lavf/61.0")=="FFmpeg / libavformat");
    assert(http("Mozilla/5.0 DVBStreamer5/10.8.669")=="DVBStreamer5 10.8.669");
    assert(http("Custom",own())==std::string("DVBStreamer5 ")+dvbstreamer5::app::kProgramVersion);
    assert(http("<script>secret</script>").empty());
    assert(srt("DVBStreamer5/10.8.669")=="DVBStreamer5 10.8.669");
    assert(srt("#!::r=live,u=secret").empty());
    assert(srt("DVBStreamer5/10.8.669,token=secret").empty());
    dvbstreamer5::http::RequestOptions o;o.userAgent="Custom";advertiseHttp(o);
    assert(o.userAgent=="Custom"&&o.headers.size()==1&&o.headers[0].second==own());
    advertiseHttp(o);assert(o.headers.size()==1);
    std::cout<<"V669 declared client identity: PASS\n";
}
