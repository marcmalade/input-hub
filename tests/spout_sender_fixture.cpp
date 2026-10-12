#include <SpoutDX/SpoutDX.h>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

int main(){
    spoutDX sender;
    if(!sender.OpenDirectX11()||!sender.SetSenderName("INPUT HUB Fixture"))return 2;
    sender.SetSenderFormat(DXGI_FORMAT_B8G8R8A8_UNORM);
    constexpr unsigned width=160,height=90;
    std::vector<std::uint8_t> pixels(width*height*4);
    int sent=0;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(14);
    while(std::chrono::steady_clock::now()<deadline){
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
            const auto i=(y*width+x)*4;
            pixels[i]=static_cast<std::uint8_t>((x+sent)%256);
            pixels[i+1]=static_cast<std::uint8_t>(y*2);
            pixels[i+2]=static_cast<std::uint8_t>(sent%256);
            pixels[i+3]=255;
        }
        if(sender.SendImage(pixels.data(),width,height,width*4))++sent;
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    sender.ReleaseSender();sender.CloseDirectX11();
    std::cout<<"SPOUT_FIXTURE frames="<<sent<<'\n';return sent>100?0:1;
}
