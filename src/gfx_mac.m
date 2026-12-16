// SPDX-License-Identifier: Apache-2.0
#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include "gfx_platform.h"
#include "gfx.h"
#include "fb_present.h"
#include "input.h"
#undef in
#undef st

/* Present at 2× design (960×540 → 1920×1080); letterbox scales the design buffer. */
#define GFX_MAC_W 1920
#define GFX_MAC_H 1080

@interface GfxView : NSView {
    NSBitmapImageRep *_rep;
    int _repW;
    int _repH;
}
@end

static void gfx_mac_blit_rep(NSBitmapImageRep *rep, uint32_t *px, int w, int h) {
    unsigned char *dst;
    if (!rep || !px || w <= 0 || h <= 0) return;
    dst = [rep bitmapData];
    /* Framebuffer row 0 = top; NSBitmapImageRep needs Y-flip in a flipped view. */
    fb_pack_rgba8(dst, px, w, h, 1);
}

@implementation GfxView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    if (_rep) [_rep drawInRect:self.bounds];
}
- (void)mouseDown:(NSEvent *)ev {
    [[self window] makeFirstResponder:self];
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    input_hub_inject_mouse((int)p.x, (int)p.y, 1);
    gfx_core_mouse_design((int)p.x, (int)p.y, 1);
    gfx_core_mark_dirty();
}
- (void)mouseUp:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    input_hub_inject_mouse((int)p.x, (int)p.y, 0);
    gfx_core_mouse_design((int)p.x, (int)p.y, 0);
    gfx_core_mark_dirty();
}
- (void)mouseDragged:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    input_hub_inject_mouse((int)p.x, (int)p.y, 1);
    gfx_core_mouse_move((int)p.x, (int)p.y, 1);
}
- (void)mouseMoved:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    gfx_core_mouse_move((int)p.x, (int)p.y, 0);
}
- (void)keyDown:(NSEvent *)ev {
    [[self window] makeFirstResponder:self];
    unsigned short code = [ev keyCode];
    NSString *chars = [ev charactersIgnoringModifiers];
    char utf8[8] = {0};
    if (chars.length > 0)
        [chars getCString:utf8 maxLength:sizeof utf8 encoding:NSUTF8StringEncoding];
    input_hub_inject_key((int)code, (int)[ev modifierFlags], utf8, 1);
    if (input_own_gui())
        input_hub_key_set((int)code, 1);
}
- (void)keyUp:(NSEvent *)ev {
    unsigned short code = [ev keyCode];
    NSString *chars = [ev charactersIgnoringModifiers];
    char utf8[8] = {0};
    int focused;
    if (chars.length > 0)
        [chars getCString:utf8 maxLength:sizeof utf8 encoding:NSUTF8StringEncoding];
    input_hub_inject_key((int)code, (int)[ev modifierFlags], utf8, 0);
    /* Ignore keyUp when we are not the key window — macOS synthesizes
     * releases on resignKey, which previously stuck the bat after scoring. */
    focused = (self.window && [self.window isKeyWindow]) ? 1 : 0;
    if (input_own_gui() && focused)
        input_hub_key_set((int)code, 0);
}
- (void)gfxEnsureRep:(int)w h:(int)h {
    if (_rep && _repW == w && _repH == h) return;
    _rep = [[NSBitmapImageRep alloc]
        initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32];
    _repW = w;
    _repH = h;
}
- (void)gfxUpdatePixels:(uint32_t *)px w:(int)w h:(int)h {
    [self gfxEnsureRep:w h:h];
    gfx_mac_blit_rep(_rep, px, w, h);
    [self setNeedsDisplay:YES];
}
@end

@interface GfxWindowDelegate : NSObject <NSWindowDelegate>
@end

static NSWindow *g_win;
static GfxView *g_view;
static GfxWindowDelegate *g_delegate;
static int g_app_ready;

/* Arrows then WASD. Same set Linux reconciles; matches KEY_*_MAC in lib/pong.ie.
 * Focus recovery writes up and down. Per-frame sync only promotes keys that are down. */
static const CGKeyCode kGfxMacPollKeys[] = {126, 125, 123, 124, 13, 1, 0, 2};

/* Full HID sync after focus returns. Regular poll only promotes keys. */
static void gfx_mac_recover_held_keys(void) {
    size_t i;
    if (!input_own_gui()) return;
    for (i = 0; i < sizeof(kGfxMacPollKeys) / sizeof(kGfxMacPollKeys[0]); i++) {
        CGKeyCode c = kGfxMacPollKeys[i];
        int hid = CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, c) ? 1 : 0;
        int ses = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, c) ? 1 : 0;
        input_hub_key_set((int)c, (hid || ses) ? 1 : 0);
    }
}

@implementation GfxWindowDelegate
- (void)windowWillClose:(NSNotification *)note {
    (void)note;
    gfx_core_set_alive(0);
}
- (void)windowDidResize:(NSNotification *)note {
    NSWindow *win = note.object;
    if (!win) return;
    NSRect fr = win.contentView.frame;
    gfx_core_fb_resize((int)fr.size.width, (int)fr.size.height);
    gfx_core_mark_dirty();
}
- (void)windowDidBecomeKey:(NSNotification *)note {
    (void)note;
    if (g_win && g_view)
        [g_win makeFirstResponder:g_view];
    gfx_mac_recover_held_keys();
}
@end

static void gfx_mac_ensure_app(void) {
    if (g_app_ready) return;
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [[NSApplication sharedApplication] activateIgnoringOtherApps:YES];
    g_app_ready = 1;
}

int gfx_platform_init(const char *title, char *err, size_t cap) {
    NSRect frame;
    NSString *t;
    if (g_win) gfx_platform_shutdown();
    if (NSScreen.mainScreen == nil) {
        if (err && cap) snprintf(err, cap, "gfx_open: no display");
        return -1;
    }
    gfx_mac_ensure_app();
    if (gfx_core_fb_resize(GFX_MAC_W, GFX_MAC_H) != 0) {
        if (err && cap) snprintf(err, cap, "gfx_open: framebuffer init failed");
        return -1;
    }
    frame = NSMakeRect(100, 100, GFX_MAC_W, GFX_MAC_H);
    g_view = [[GfxView alloc] initWithFrame:frame];
    g_win = [[NSWindow alloc] initWithContentRect:frame
                                        styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                   NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
                                          backing:NSBackingStoreBuffered defer:NO];
    /* ARC owns g_win — do not also auto-release on close (over-release on reopen). */
    [g_win setReleasedWhenClosed:NO];
    t = title ? [NSString stringWithUTF8String:title] : @"Shakti GFX";
    [g_win setContentView:g_view];
    [g_win setTitle:t];
    g_delegate = [[GfxWindowDelegate alloc] init];
    [g_win setDelegate:g_delegate];
    [g_win setAcceptsMouseMovedEvents:YES];
    [g_win makeKeyAndOrderFront:nil];
    [g_win makeFirstResponder:g_view];
    [NSApp activateIgnoringOtherApps:YES];
    return 0;
}

void gfx_platform_shutdown(void) {
    if (g_win) {
        [g_win setDelegate:nil];
        [g_win setContentView:nil];
        [g_win orderOut:nil];
        g_win = nil;
    }
    g_view = nil;
    g_delegate = nil;
}

void gfx_platform_present(void) {
    uint32_t *px;
    int w, h;
    if (!g_view) return;
    px = gfx_core_present_pixels();
    w = gfx_core_present_width();
    h = gfx_core_present_height();
    if (!px || w <= 0 || h <= 0) return;
    [g_view gfxUpdatePixels:px w:w h:h];
}

/* Poll path: only promote HID-down keys. Never clear — call-count debounce
 * previously fired multiple times per frame via tick+physics sync. */
static void gfx_mac_sync_keys(void) {
    size_t i;
    if (!input_own_gui()) return;
    for (i = 0; i < sizeof(kGfxMacPollKeys) / sizeof(kGfxMacPollKeys[0]); i++) {
        CGKeyCode c = kGfxMacPollKeys[i];
        int hid = CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, c) ? 1 : 0;
        int ses = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, c) ? 1 : 0;
        if (hid || ses)
            input_hub_key_set((int)c, 1);
    }
}

int gfx_platform_poll(void) {
    NSEvent *ev;
    if (!gfx_core_is_alive()) return 0;
    for (;;) {
        ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                untilDate:[NSDate distantPast]
                                   inMode:NSDefaultRunLoopMode
                                  dequeue:YES];
        if (!ev) break;
        [NSApp sendEvent:ev];
    }
    /* Do not call makeKeyAndOrderFront every frame — that resigns/becomes key
     * and synthesizes keyUps after scoring. */
    if (g_win && g_view && [g_win isKeyWindow] && [g_win firstResponder] != g_view)
        [g_win makeFirstResponder:g_view];
    return gfx_core_is_alive() ? 0 : -1;
}

void gfx_platform_sync_keys(void) {
    gfx_mac_sync_keys();
}

int gfx_platform_present_gpu(void) { return 0; }

int gfx_platform_screen_size(int *w, int *h) {
    if (w) *w = 0;
    if (h) *h = 0;
    return -1;
}

void gfx_platform_set_fullscreen(int on) { (void)on; }
