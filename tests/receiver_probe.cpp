// Test-only. Never opens a device unless the caller explicitly requests an
// exact synthetic fixture name. No frames, identifiers or titles are saved.
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <cstdio>
#include <string>
#include <algorithm>
using Microsoft::WRL::ComPtr;
#define REQUIRE_HR(x) do { HRESULT hr_=(x); if(FAILED(hr_)) {std::printf("%s 0x%08lX\n",#x,hr_); return 2;} } while(false)

// Synthetic red, blue and green tiles. Neutral frames are not evidence of motion.
wchar_t marker(int u,int v) {
    if(v>165 && u<125) return L'A';
    if(u>165 && v<125) return L'B';
    if(u<90 && v<90) return L'C';
    return 0;
}

int exercise(IMFActivate* device,wchar_t expected,UINT32 width,UINT32 height,UINT32 fps) {
    ComPtr<IMFMediaSource> source;
    const auto start=GetTickCount64();
    REQUIRE_HR(device->ActivateObject(IID_PPV_ARGS(&source)));
    ComPtr<IMFSourceReader> reader;
    REQUIRE_HR(MFCreateSourceReaderFromMediaSource(source.Get(),nullptr,&reader));
    constexpr auto stream=static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    ComPtr<IMFMediaType> chosen;
    for(DWORD index=0;;++index) {
        ComPtr<IMFMediaType> type;
        const HRESULT hr=reader->GetNativeMediaType(stream,index,&type);
        if(hr==MF_E_NO_MORE_TYPES) break;
        REQUIRE_HR(hr);
        UINT32 w{},h{},num{},den{};
        GUID subtype{};
        if(SUCCEEDED(MFGetAttributeSize(type.Get(),MF_MT_FRAME_SIZE,&w,&h)) &&
           SUCCEEDED(MFGetAttributeRatio(type.Get(),MF_MT_FRAME_RATE,&num,&den)) &&
           SUCCEEDED(type->GetGUID(MF_MT_SUBTYPE,&subtype)) && subtype==MFVideoFormat_NV12) {
            std::printf("offered NV12 %u x %u @ %u/%u\n",w,h,num,den);
            if(width==w && height==h && den && fps*den==num) chosen=type;
        }
    }
    if(!chosen) {std::puts("requested mode not offered"); return 3;}
    REQUIRE_HR(reader->SetCurrentMediaType(stream,nullptr,chosen.Get()));
    ComPtr<IMFMediaType> actual;
    REQUIRE_HR(reader->GetCurrentMediaType(stream,&actual));
    UINT32 w{},h{},num{},den{};
    GUID sub{};
    REQUIRE_HR(actual->GetGUID(MF_MT_SUBTYPE,&sub));
    REQUIRE_HR(MFGetAttributeSize(actual.Get(),MF_MT_FRAME_SIZE,&w,&h));
    REQUIRE_HR(MFGetAttributeRatio(actual.Get(),MF_MT_FRAME_RATE,&num,&den));
    if(sub!=MFVideoFormat_NV12 || w!=width || h!=height || !den || fps*den!=num) return 4;
    std::printf("negotiated NV12 %u x %u @ %u/%u\n",w,h,num,den);
    int last=-1,changes=0,samples=0;
    ULONGLONG first{},change{},gap{};
    LONGLONG prev=-1;
    while(GetTickCount64()-start<36000) {
        ComPtr<IMFSample> sample;
        DWORD flags{};
        LONGLONG timestamp{};
        REQUIRE_HR(reader->ReadSample(stream,0,nullptr,&flags,&timestamp,&sample));
        if(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_ENDOFSTREAM|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) return 5;
        if(!sample) continue;
        if(timestamp<prev) return 5;
        prev=timestamp;
        ComPtr<IMFMediaBuffer> buffer;
        REQUIRE_HR(sample->ConvertToContiguousBuffer(&buffer));
        BYTE* bytes{}; DWORD count{};
        REQUIRE_HR(buffer->Lock(&bytes,nullptr,&count));
        // Tight NV12 only. Refuse unknown layouts rather than guessing stride.
        if(count!=size_t(w)*h*3/2) {buffer->Unlock();return 6;}
        auto center=size_t(w)*h + size_t(w)*(h/4) + (w/2 & ~1u);
        const auto observed=marker(bytes[center],bytes[center+1]);
        int phase=bytes[size_t(w)*(h/2)+w/6]>175;
        buffer->Unlock();
        auto now=GetTickCount64();
        if(observed!=expected) {
            if(!first && !observed && now-start<5000) continue;
            std::puts("Unexpected marker or signal lost"); return 7;
        }
        ++samples;
        if(!first) first=change=now;
        gap=std::max(gap,now-change);
        if(last>=0 && phase!=last) {++changes; change=now;}
        last=phase;
        if(now-first>=30000) {
            std::printf("samples=%d elapsed=%llu ms\n",samples,now-first);
            std::printf("first=%llu ms changes=%d longest gap=%llu ms\n",first-start,changes,gap);
            return first-start<=5000 && changes>=55 && gap<=2000 ? 0 : 8;
        }
    }
    std::puts(first?"Insufficient motion interval":"No verified sample. Check producer and device.");
    return 9;
}
int probe(int argc,wchar_t** argv) {
    ComPtr<IMFAttributes> attr;
    REQUIRE_HR(MFCreateAttributes(&attr,1));
    REQUIRE_HR(attr->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    IMFActivate** devices=nullptr;
    UINT32 n{};
    REQUIRE_HR(MFEnumDeviceSources(attr.Get(),&devices,&n));
    ComPtr<IMFActivate> chosen;
    unsigned matches=0;
    for(UINT32 i=0;i<n;i++) {
        wchar_t* label=nullptr;
        if(SUCCEEDED(devices[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME,&label,nullptr))) {
            if(argc==5 && std::wstring(label)==std::wstring(L"FID-")+argv[1]+L" (Windows Virtual Camera)") {
                ++matches;
                chosen=devices[i];
            }
            CoTaskMemFree(label);
        }
        devices[i]->Release();
    }
    CoTaskMemFree(devices);
    std::printf("enumerated %u video sources\n",n);
    if(argc==1) return 0;
    if(matches!=1) {std::printf("exact fixture matches=%u\n",matches);return 1;}
    auto result=exercise(chosen.Get(),*argv[1],_wtoi(argv[2]),_wtoi(argv[3]),_wtoi(argv[4]));
    const HRESULT shutdown=chosen->ShutdownObject();
    if(FAILED(shutdown)) {
        std::printf("shutdown 0x%08lX\n",shutdown);
        if(!result) return 11;
    }
    return result;
}
int wmain(int argc,wchar_t** argv) {
    if(argc==2 && !wcscmp(argv[1],L"--self-test")) {
        if(marker(95,230)!=L'A' || marker(230,105)!=L'B' || marker(52,30)!=L'C' || marker(128,128)) return 12;
        std::puts("PASS A/B/C and neutral synthetic chroma");
        return 0;
    }
    if(argc!=1 && (argc!=5 || (wcscmp(argv[1],L"A") && wcscmp(argv[1],L"B") && wcscmp(argv[1],L"C")))) return 10;
    REQUIRE_HR(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    REQUIRE_HR(MFStartup(MF_VERSION));
    auto result=probe(argc,argv);
    MFShutdown();
    CoUninitialize();
    return result;
}
