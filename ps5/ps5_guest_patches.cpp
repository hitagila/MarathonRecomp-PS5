// PS5-only overrides of recompiled guest functions.

#include <api/Marathon.h>
#include <kernel/memory.h>
#include <os/logger.h>

#include <atomic>

// Sonicteam::SoX::Graphics::Xenon::DeviceXenon virtual at 0x8289C5C0: sets
// the byte at +0x150, which makes FrameBufferObjectXenon (sub_828B4958) call
// the game's own D3D tiling code (sub_82559928 -> sub_82554218) on the device
// at +0x154. That device is the host's GuestDevice (CreateDevice is hooked),
// whose command-ring fields are empty, so the ring allocator returns null and
// the game writes through it (crash entering the first stage of Sonic's
// story). Leave the flag clear so the frame buffer takes the path the rest of
// the game uses, and log who asked, once, to find the trigger.
PPC_FUNC_IMPL(__imp__sub_8289C5C0);
PPC_FUNC(sub_8289C5C0)
{
    static std::atomic<uint32_t> s_calls{ 0 };
    if (s_calls.fetch_add(1) == 0)
    {
        // Guest return addresses: lr, then the saved LRs up the back chain
        // (a frame's LR is stored 8 bytes below the caller's stack pointer).
        uint32_t lrs[4] = { uint32_t(ctx.lr), 0, 0, 0 };
        uint32_t sp = ctx.r1.u32;
        for (int i = 1; i < 4 && sp; i++)
        {
            sp = PPC_LOAD_U32(sp);
            if (!sp)
                break;
            lrs[i] = PPC_LOAD_U32(sp - 8);
        }
        LOGFN_ERROR("DeviceXenon tiling flag requested (device 0x{:08X}); ignored. Callers: {:08X} {:08X} {:08X} {:08X}",
            ctx.r3.u32, lrs[0], lrs[1], lrs[2], lrs[3]);
    }
}
