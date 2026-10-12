#include <SpoutDX/SpoutDX.h>
#include <chrono>
#include <algorithm>
#include <iostream>
#include <thread>
#include <vector>

int main(int argc,char** argv){
    const char* target=argc>1?argv[1]:"INPUT HUB Motion";
    spoutDX receiver;
    if(!receiver.OpenDirectX11()){std::cerr<<"SPOUT_PROBE DirectX11 unavailable\n";return 2;}
    receiver.SetReceiverName(target);
    int connected=0,new_frames=0,pixel_reads=0;unsigned width=0,height=0;
    std::vector<unsigned char> pixels;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(12);
    while(std::chrono::steady_clock::now()<deadline){
        if(receiver.ReceiveTexture()&&receiver.IsConnected()){
            ++connected;
            if(receiver.IsFrameNew())++new_frames;
            width=receiver.GetSenderWidth();height=receiver.GetSenderHeight();
            if(width&&height){
                if(pixels.size()!=static_cast<std::size_t>(width)*height*4)pixels.assign(static_cast<std::size_t>(width)*height*4,0xAA);
                if(auto* texture=receiver.GetSenderTexture()){
                    if(receiver.ReadTexurePixels(texture,pixels.data())&&
                        std::any_of(pixels.begin(),pixels.end(),[](unsigned char byte){return byte!=0xAA;}))++pixel_reads;
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    std::cout<<"SPOUT_PROBE sender="<<target<<" connected_polls="<<connected
        <<" new_frame_flags="<<new_frames<<" pixel_reads="<<pixel_reads
        <<" width="<<width<<" height="<<height<<'\n';
    receiver.ReleaseReceiver();receiver.CloseDirectX11();
    return connected>0&&pixel_reads>2&&width>0&&height>0?0:1;
}
