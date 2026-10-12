#define LEAP_EXPORT __declspec(dllexport)
#include <LeapC.h>
#include <chrono>
#include <thread>
#include <atomic>
std::atomic<unsigned> image_requests{};
struct MockConnection {int events{};LEAP_TRACKING_EVENT frame{};};
extern "C" {
LEAP_EXPORT eLeapRS LEAP_CALL LeapCreateConnection(const LEAP_CONNECTION_CONFIG*,LEAP_CONNECTION* out){*out=reinterpret_cast<LEAP_CONNECTION>(new MockConnection);return eLeapRS_Success;}
LEAP_EXPORT eLeapRS LEAP_CALL LeapOpenConnection(LEAP_CONNECTION){return eLeapRS_Success;}
LEAP_EXPORT eLeapRS LEAP_CALL LeapPollConnection(LEAP_CONNECTION connection,uint32_t,LEAP_CONNECTION_MESSAGE* message){
    auto& mock=*reinterpret_cast<MockConnection*>(connection);std::this_thread::sleep_for(std::chrono::milliseconds(8));
    if(mock.events++==0){message->type=eLeapEventType_LogEvent;return eLeapRS_Success;}
    if(mock.events==2){message->type=eLeapEventType_Connection;return eLeapRS_Success;}
    message->type=eLeapEventType_Tracking;mock.frame.tracking_frame_id=mock.events;mock.frame.info.frame_id=mock.events;message->tracking_event=&mock.frame;return eLeapRS_Success;
}
LEAP_EXPORT void LEAP_CALL LeapDestroyConnection(LEAP_CONNECTION connection){std::this_thread::sleep_for(std::chrono::milliseconds(300));delete reinterpret_cast<MockConnection*>(connection);}
LEAP_EXPORT eLeapRS LEAP_CALL LeapRequestImages(LEAP_CONNECTION,const LEAP_IMAGE_FRAME_DESCRIPTION*,LEAP_IMAGE_FRAME_REQUEST_TOKEN*){++image_requests;return eLeapRS_UnknownError;}
LEAP_EXPORT unsigned LEAP_CALL MockImageRequests(){return image_requests.load();}
LEAP_EXPORT eLeapRS LEAP_CALL LeapCancelImageFrameRequest(LEAP_CONNECTION,LEAP_IMAGE_FRAME_REQUEST_TOKEN){return eLeapRS_Success;}
}
