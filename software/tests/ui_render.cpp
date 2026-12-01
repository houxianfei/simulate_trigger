// Hardware-free offscreen QA, adapted from PD's D3D11/WIC renderer.
#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "ui/ui.h"
#include <filesystem>
#include <stdexcept>
#include <iostream>
using Microsoft::WRL::ComPtr;
static void check(HRESULT result) {
    if (FAILED(result)) {
        throw std::runtime_error("Offscreen rendering/WIC failed: " + std::to_string(result));
    }
}

static void png(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* texture,
    const std::filesystem::path& path) {
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = 0;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    check(device->CreateTexture2D(&description, nullptr, &staging));
    context->CopyResource(staging.Get(), texture);
    D3D11_MAPPED_SUBRESOURCE pixels{};
    check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &pixels));
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> stream;
    check(factory->CreateStream(&stream));
    check(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;
    check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    check(encoder->CreateNewFrame(&frame, nullptr));
    check(frame->Initialize(nullptr));
    check(frame->SetSize(description.Width, description.Height));
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppRGBA;
    check(frame->SetPixelFormat(&format));
    auto* data = static_cast<BYTE*>(pixels.pData);
    std::vector<BYTE> converted;
    // WIC's PNG encoder may negotiate BGRA despite the RGBA request.
    if (format == GUID_WICPixelFormat32bppBGRA) {
        converted.assign(data, data + pixels.RowPitch * description.Height);
        for (unsigned y=0; y<description.Height; ++y)
            for (unsigned x=0; x<description.Width; ++x)
                std::swap(converted[y*pixels.RowPitch+x*4], converted[y*pixels.RowPitch+x*4+2]);
        data = converted.data();
    } else if (format != GUID_WICPixelFormat32bppRGBA) {
        throw std::runtime_error("Unsupported PNG pixel format");
    }
    check(frame->WritePixels(description.Height, pixels.RowPitch, pixels.RowPitch * description.Height, data));
    check(frame->Commit());
    check(encoder->Commit());
    context->Unmap(staging.Get(), 0);
}


void render(const std::filesystem::path& path, unsigned width, unsigned height, bool running, bool error) {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width;
    desc.Height=height;
    desc.MipLevels=1;
    desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11RenderTargetView> target;
    check(device->CreateTexture2D(&desc,nullptr,&texture));
    check(device->CreateRenderTargetView(texture.Get(),nullptr,&target));
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    io.DisplaySize=ImVec2(static_cast<float>(width),static_cast<float>(height));
    io.DeltaTime=1.0f/60;
    ImGui::StyleColorsDark();
    io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeui.ttf",18);
    ImGui_ImplDX11_Init(device.Get(),context.Get());
    const auto settings_folder = path.parent_path() / path.stem();
    const auto settings_path = settings_folder / L"camera_trigger.ini";
    Trigger::Settings remembered;
    remembered.simulation = true;
    remembered.serial = "SIM-TRIGGER";
    remembered.parameters.frequency = 2345678;
    remembered.parameters.duty = 37.5;
    remembered.parameters.count = 123456;
    remembered.parameters.continuous = true;
    remembered.parameters.reverse = true;
    std::string message;
    if (!Trigger::save_settings(settings_path, remembered, message))
        throw std::runtime_error(message);
    {
        Trigger::ui application(true, settings_folder);
        Trigger::Snapshot state;
        state.connected=!error;
        state.simulation=true;
        state.connection_revision=1;
        state.running=running;
        state.serial="SIM-TRIGGER";
        state.firmware=0x00010000;
        state.config.period=17;
        state.config.high=9;
        state.config.count=10000000;
        state.config.mode=2;
        state.emitted=4300000;
        state.message=error ? "Connection released after error; device may still be running" : running ? "Running" : "Idle";
        state.devices={{"SIM-TRIGGER","Simulation",false}};
        if(error) state.error="Register response timed out. Reconnect the device.";
        for(int i=0;i<4;++i) {
            if (i == 2) state.connection_revision = 2; // Reconnect with different device parameters.
            if(i) ImGui::SetWindowSize("Main UI - Camera Trigger",io.DisplaySize,ImGuiCond_Always);
            ImGui_ImplDX11_NewFrame();
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);
            application.draw(state);
            ImGui::Render();
            const float color[4]={0.08f,0.08f,0.08f,1};
            context->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
            context->ClearRenderTargetView(target.Get(),color);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        }
        if(ImGui::FindWindowByName("Main UI - Camera Trigger")->Size.x > width+1)
            throw std::runtime_error("UI did not resize");
        png(device.Get(),context.Get(),texture.Get(),path);
    }
    {
        Trigger::ui reopened(true, settings_folder);
    }
    Trigger::Settings restored;
    if (!Trigger::load_settings(settings_path, restored, message) ||
        Trigger::serialize(restored) != Trigger::serialize(remembered))
        throw std::runtime_error("Reopen/reconnect overwrote remembered parameters");
    ImGui_ImplDX11_Shutdown();
    ImGui::DestroyContext();
}
int main() {
    try {
        check(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        wchar_t executable[32768]{};
        GetModuleFileNameW(nullptr,executable,static_cast<DWORD>(std::size(executable)));
        const auto output=std::filesystem::path(executable).parent_path()/L"qa";
        std::filesystem::create_directories(output);
        render(output/L"idle.png",760,720,false,false);
        render(output/L"running.png",760,720,true,false);
        render(output/L"small.png",600,520,false,false);
        render(output/L"error.png",760,720,false,true);
        CoUninitialize();
        std::cout<<"PASS UI rendering: "<<output.u8string()<<'\n';
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
