/*
 Copyright (C) 2015 Apple Inc. All Rights Reserved.
 See LICENSE.txt for this sample’s licensing information
 
 Abstract:
 Normalscreen window class.
  All logic here could have been done in the window controller except that, by default, borderless windows cannot be made key and input cannot go to them.
  Therefore, this class exists to override canBecomeKeyWindow allowing this borderless window to accept inputs.
  This class is not part of the NIB and entirely managed in code by the window controller.
 */

#import "HalloweenNormalscreenWindow.h"

@implementation HalloweenNormalscreenWindow

-(instancetype) init
{
	// Get the visible screen area (excluding menu bar and dock)
	NSRect visibleRect = [[NSScreen mainScreen] visibleFrame];
	NSRect fullScreenRect = [[NSScreen mainScreen] frame];

	// Calculate window size that fits within the visible area
	// Leave some margin for the title bar and padding
	CGFloat titleBarHeight = 22.0; // Standard macOS title bar height
	CGFloat padding = 20.0; // Some padding from screen edges

	CGFloat maxWidth = visibleRect.size.width - padding * 2;
	CGFloat maxHeight = visibleRect.size.height - titleBarHeight - padding * 2;

	// Start with the visible frame size, but constrain to available space
	CGFloat windowWidth = MIN(fullScreenRect.size.width, maxWidth);
	CGFloat windowHeight = MIN(fullScreenRect.size.height, maxHeight);

	// Maintain 16:9 aspect ratio if we need to scale down
	CGFloat targetAspect = 16.0 / 9.0;
	CGFloat currentAspect = windowWidth / windowHeight;

	if (currentAspect > targetAspect) {
		// Width is too wide, constrain by height
		windowWidth = windowHeight * targetAspect;
	} else {
		// Height is too tall, constrain by width
		windowHeight = windowWidth / targetAspect;
	}

	// Center the window on screen
	CGFloat windowX = visibleRect.origin.x + (visibleRect.size.width - windowWidth) / 2;
	CGFloat windowY = visibleRect.origin.y + (visibleRect.size.height - windowHeight) / 2;

	NSRect windowRect = NSMakeRect(windowX, windowY, windowWidth, windowHeight);

	NSLog(@"Screen visible: %.0fx%.0f, Window: %.0fx%.0f at (%.0f, %.0f)",
		  visibleRect.size.width, visibleRect.size.height,
		  windowWidth, windowHeight, windowX, windowY);

	// Initialize the window with the calculated size
	self = [super initWithContentRect:windowRect
							styleMask:NSTitledWindowMask | NSClosableWindowMask
							  backing:NSBackingStoreBuffered
								defer:YES];

	// Set the window level to normal (not above menu bar for windowed mode)
	[self setLevel:NSNormalWindowLevel];

	// Set opaque
	[self setOpaque:YES];

	// Hide this when user switches to another window (or app)
	[self setHidesOnDeactivate:NO];

	return self;
}

-(BOOL) canBecomeKeyWindow
{
	// Return yes so that this borderless window can receive input
	return YES;
}

- (void) keyDown:(NSEvent *)event
{
	// Implement keyDown since controller will not get [ESC] key event which
	// the controller uses to kill fullscreen
	[[self windowController] keyDown:event];
}

- (void) mouseMoved:(NSEvent *)theEvent
{
	[[self windowController] mouseMoved:theEvent];
}

@end
