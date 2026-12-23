#include "platform/macos_menubar_helper.h"

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include <algorithm>
#include <cstddef>
#include <sstream>

@interface TMStatusItemTarget : NSObject
@property(nonatomic, assign) std::function<void(bool)>* callback;
- (void)handleStatusClick:(id)sender;
@end

@implementation TMStatusItemTarget
- (void)handleStatusClick:(id)sender {
    (void)sender;
    if (!self.callback || !(*self.callback)) {
        return;
    }
    NSEvent* event = [NSApp currentEvent];
    const bool is_right =
        (event != nil) &&
        (event.type == NSEventTypeRightMouseUp ||
         (event.modifierFlags & NSEventModifierFlagControl) != 0);
    (*self.callback)(is_right);
}
@end

namespace tm_linux {

namespace {

std::size_t Utf8DisplayColumns(const std::string& s) {
    // Approximate monospace column count by counting UTF-8 code points.
    std::size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

std::string PadRight(const std::string& s, std::size_t width) {
    const std::size_t cols = Utf8DisplayColumns(s);
    if (cols >= width) {
        return s;
    }
    return s + std::string(width - cols, ' ');
}

std::string FormatItemText(const MacosMenubarItem& item) {
    if (item.label.empty()) {
        return item.value;
    }
    if (item.value.empty()) {
        return item.label;
    }
    return item.label + " " + item.value;
}

}  // namespace

struct MacosMenubarHelper::Impl {
    NSStatusItem* status_item = nil;
    TMStatusItemTarget* target = nil;
    std::function<void(bool)> click_callback;
    bool visible = false;
};

MacosMenubarHelper::MacosMenubarHelper() : impl_(new Impl()) {}

MacosMenubarHelper::~MacosMenubarHelper() {
    SetVisible(false);
    delete impl_;
    impl_ = nullptr;
}

bool MacosMenubarHelper::IsSupported() {
    return true;
}

void MacosMenubarHelper::SetVisible(bool visible) {
    if (!impl_ || impl_->visible == visible) {
        return;
    }
    @autoreleasepool {
        if (visible) {
            NSStatusBar* bar = [NSStatusBar systemStatusBar];
            impl_->status_item = [bar statusItemWithLength:NSVariableStatusItemLength];
            impl_->target = [[TMStatusItemTarget alloc] init];
            impl_->target.callback = &impl_->click_callback;

            NSStatusBarButton* btn = impl_->status_item.button;
            if (btn != nil) {
                btn.target = impl_->target;
                btn.action = @selector(handleStatusClick:);
                [btn sendActionOn:(NSEventMaskLeftMouseUp | NSEventMaskRightMouseUp)];
                btn.title = @"TrafficMonitor";
            }
            impl_->visible = true;
        } else {
            if (impl_->status_item != nil) {
                [[NSStatusBar systemStatusBar] removeStatusItem:impl_->status_item];
                impl_->status_item = nil;
            }
            if (impl_->target != nil) {
                impl_->target.callback = nullptr;
                impl_->target = nil;
            }
            impl_->visible = false;
        }
    }
}

bool MacosMenubarHelper::IsVisible() const {
    return impl_ && impl_->visible;
}

void MacosMenubarHelper::SetClickCallback(std::function<void(bool right_click)> callback) {
    if (!impl_) {
        return;
    }
    impl_->click_callback = std::move(callback);
}

void MacosMenubarHelper::UpdateDisplay(const std::vector<MacosMenubarItem>& items, bool horizontal,
                                       const std::string& tooltip) {
    if (!impl_ || !impl_->visible || impl_->status_item == nil) {
        return;
    }
    @autoreleasepool {
        NSStatusBarButton* btn = impl_->status_item.button;
        if (btn == nil) {
            return;
        }

        if (items.empty()) {
            btn.attributedTitle = [[NSAttributedString alloc]
                initWithString:@"TrafficMonitor"
                    attributes:@{
                        NSFontAttributeName :
                            [NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightMedium]
                    }];
        } else if (horizontal || items.size() == 1) {
            std::string line;
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (i > 0) {
                    line += "  ";
                }
                line += FormatItemText(items[i]);
            }
            NSString* nsText = [NSString stringWithUTF8String:line.c_str()];
            if (nsText != nil) {
                NSDictionary* attrs = @{
                    NSFontAttributeName :
                        [NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightMedium],
                };
                btn.attributedTitle = [[NSAttributedString alloc] initWithString:nsText
                                                                      attributes:attrs];
            }
        } else {
            // Two-row compact stacked layout (matches Windows/Linux taskbar bar)
            const std::size_t num_cols = (items.size() + 1) / 2;
            std::string row0;
            std::string row1;
            for (std::size_t col = 0; col < num_cols; ++col) {
                const std::size_t idx0 = col * 2;
                const std::size_t idx1 = idx0 + 1;
                const std::string t0 = FormatItemText(items[idx0]);
                const std::string t1 = (idx1 < items.size()) ? FormatItemText(items[idx1]) : "";
                const std::size_t col_w =
                    std::max(Utf8DisplayColumns(t0), Utf8DisplayColumns(t1));
                if (col > 0) {
                    row0 += "  ";
                    row1 += "  ";
                }
                row0 += (col + 1 < num_cols) ? PadRight(t0, col_w) : t0;
                row1 += (col + 1 < num_cols) ? PadRight(t1, col_w) : t1;
            }
            const std::string combined = row0 + "\n" + row1;
            NSString* nsText = [NSString stringWithUTF8String:combined.c_str()];
            if (nsText != nil) {
                NSMutableParagraphStyle* style = [[NSMutableParagraphStyle alloc] init];
                style.maximumLineHeight = 10.0;
                style.minimumLineHeight = 10.0;
                style.lineSpacing = 0.0;
                style.paragraphSpacing = 0.0;
                style.alignment = NSTextAlignmentLeft;
                style.lineBreakMode = NSLineBreakByClipping;

                NSDictionary* attrs = @{
                    NSFontAttributeName :
                        [NSFont monospacedDigitSystemFontOfSize:9.0 weight:NSFontWeightMedium],
                    NSParagraphStyleAttributeName : style,
                    NSBaselineOffsetAttributeName : @(-1.0),
                };
                btn.attributedTitle = [[NSAttributedString alloc] initWithString:nsText
                                                                      attributes:attrs];
            }
        }

        if (!tooltip.empty()) {
            NSString* nsTip = [NSString stringWithUTF8String:tooltip.c_str()];
            btn.toolTip = (nsTip != nil) ? nsTip : @"";
        } else {
            btn.toolTip = nil;
        }
    }
}

}  // namespace tm_linux

#endif  // __APPLE__
