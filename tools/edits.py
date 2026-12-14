# Character offsets in the pinned source, with LF line endings.
# Work backwards so the insertions don't move later offsets.
changes = {
    'Gridrunner': [
        (5451, 5451, """\
#include <vector>
#include <algorithm>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "runtime.h"
#include "camera.h"
#include "impact.h"
#include "pilot.h"
#include "laser.h"
"""),
        (14912, 14931, ' '),
        (14957, 14993, ''),
        (15025, 15025, """\
  p->BackBufferWidth=1600;p->BackBufferHeight=1200;

"""),
        (27440, 27440, 'namespace vr { void target(IDirect3DSurface9*); }\n'),
        (27571, 27571, '  if(!index)vr::target(surface);\n'),
        (30373, 30373, '#include "upload.inl"\n'),
        (30548, 30557, '  auto hr='),
        (30636, 30636, """\
  if(SUCCEEDED(hr) && out && *out && len==32768*24 && (usage&D3DUSAGE_DYNAMIC) && !fvf)
    vr::Upload::watch(*out);
  if(SUCCEEDED(hr) && out && *out && len==32768*44 && (usage&D3DUSAGE_DYNAMIC) && !fvf){
    vr::Upload::quads=*out;
    vr::Upload::quadReady=false;
  }
  return hr;
"""),
        (32054, 32054, """\
#undef DEV
HRESULT ProcessPad(void*,DWORD,void*,HRESULT);
void VirtualPad(void*);
#include "pad.inl"
#include "grid.inl"
#include "language.inl"
#define DEV IDirect3DDevice9* dev
"""),
        (32132, 32132, """\
  if(t==D3DPT_POINTLIST && vr::sprites.draw(dev,a,b))return D3D_OK;
  if(t==D3DPT_TRIANGLELIST && b==2 && vr::sprites.effect(dev,a))return D3D_OK;
  vr::Layer layer(dev);
"""),
        (32383, 32383, '  vr::Layer layer(dev);\n'),
        (32665, 32665, '  vr::Layer layer(dev);\n'),
        (33275, 33275, '  vr::Layer layer(dev);\n'),
        (44756, 44756, '  vr::reset();\n'),
        (49647, 49656, """\
  vr::present(dev);
  if(!vr::active)Cap();
"""),
        (50223, 50223, '    vr::game=*out;\n'),
        (73279, 73279, '  if(JoySlot(dev)==0)pad::range(prop,static_cast<const DIPROPHEADER*>(hdr));\n'),
        (78949, 78949, """\
void VirtualPad(void* device){
  if(!g_joy_count){g_joys[g_joy_count++]=device;g_pad_present=true;ApplyCursor();}
}
"""),
        (79078, 79078, """\
  if(SUCCEEDED(hr) && data && size>=sizeof(DIJOYSTATE) && JoySlot(dev)==0)
    pad::write(*static_cast<DIJOYSTATE*>(data),true);
  return ProcessPad(dev,size,data,hr);
}
HRESULT ProcessPad(void* dev, DWORD size, void* data, HRESULT hr){
"""),
        (79384, 79384, '    vr::steer(*static_cast<DIJOYSTATE*>(data));\n'),
        (82366, 82366, '  if(guid==pad::id && out && !outer){*out=new pad::Controller();return DI_OK;}\n'),
        (84569, 84569, """\
  if(SUCCEEDED(hr) && out && *out)
    PatchVtbl(*out,4,reinterpret_cast<void*>(&pad::list),reinterpret_cast<void**>(&pad::enumerate));
"""),
        (88810, 88810, """\
    HookImport("USER32.dll","DialogBoxParamA",reinterpret_cast<void*>(&languageDialog),
               reinterpret_cast<void**>(&realDialog));
"""),
    ],
    'SpaceGiraffe': [
        (2006, 2006, """\
#ifdef SG_VR
#include <vector>
#include <algorithm>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "camera.h"
#include "steer.h"
#include "laser.h"
#ifndef SG_PREVIEW
#include "runtime.h"
#endif
#endif
"""),
        (3957, 3957, """\
#if defined(SG_INTEROP_TEST) || defined(SG_TEST_DXVK)
    g_real = LoadLibraryW((ExeDir()+L"dxvk9.dll").c_str());
#else
"""),
        (4029, 4029, '#endif\n'),
        (10628, 10628, """\
#ifdef SG_VR
  // Leave the game's 4:3 camera and HUD layout intact.
  p->BackBufferWidth=1200;
  p->BackBufferHeight=900;
#endif
"""),
        (11231, 11231, """\
#ifdef SG_DIAGNOSTIC
#include "diagnostic.inl"
#elif defined(SG_VR)
namespace vr {void steer(DIJOYSTATE&);}
#include "pad.inl"
#include "render.inl"
#endif
"""),
        (11318, 11318, """\
#ifdef SG_DIAGNOSTIC
  probe::stereo::reset();
#elif defined(SG_VR)
  vr::reset();
#endif
"""),
        (12594, 12594, """\
#ifdef SG_DIAGNOSTIC
  probe::present(dev);
#elif defined(SG_VR)
  vr::present(dev);
#endif
"""),
        (13037, 13046, """\
#if defined(SG_VR) && !defined(SG_PREVIEW) && !defined(SG_INTEROP_TEST)
  if(!vr::active)
#endif
    Cap();
"""),
        (13550, 13550, """\
#ifdef SG_DIAGNOSTIC
    probe::install(*out);
#elif defined(SG_VR)
    vr::install(*out);
#endif
"""),
        (15248, 15248, """\
#ifdef SG_VR
  if(dev==g_joy)pad::range(prop,static_cast<const DIPROPHEADER*>(hdr));
#endif
"""),
        (16309, 16309, """\
#ifdef SG_VR
  if(dev==g_joy && SUCCEEDED(hr) && data && (size==sizeof(DIJOYSTATE) || size==sizeof(DIJOYSTATE2)))
    pad::write(*static_cast<DIJOYSTATE*>(data),true);
#endif
"""),
        (17979, 17979, """\
#ifdef SG_VR
  if(guid==pad::id && out && !outer){*out=new pad::Controller;return DI_OK;}
#endif
"""),
        (19168, 19168, """\
#ifdef SG_VR
  if(SUCCEEDED(hr) && out && *out && iid==IID_IDirectInput8A)
    PatchVtbl(*out,4,reinterpret_cast<void*>(&pad::list),reinterpret_cast<void**>(&pad::enumerate));
#endif
"""),
    ],
}


def adapt(name, data):
    text = data.decode("utf-8-sig").replace("\r\n", "\n")
    for start, end, replacement in reversed(changes[name]):
        text = text[:start] + replacement + text[end:]
    return text
