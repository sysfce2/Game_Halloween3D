/*
 Copyright (C) 2015 Apple Inc. All Rights Reserved.
 See LICENSE.txt for this sample’s licensing information
 
 Abstract:
 The OpenGLRenderer class creates and draws objects.
  Most of the code is OS independent.
 */

#import "OpenGLRenderer.h"
#import "matrixUtil.h"
#import "imageUtil.h"
#import "modelUtil.h"
#import "sourceUtil.h"
#import <AppKit/AppKit.h>

#import "halloweenbridge.h"
#include <unistd.h>

// Include game headers for accessing screen dimensions
#include "alloween.h"


// Toggle this to disable vertex buffer objects
// (i.e. use client-side vertex array objects)
// This must be 1 if using the GL3 Core Profile on the Mac
#define USE_VERTEX_BUFFER_OBJECTS 0 // 1

// Toggle this to disable the rendering the reflection
// and setup of the GLSL progam, model and FBO used for 
// the reflection.
#define RENDER_REFLECTION 0 // 1

// Indicies to which we will set vertex array attibutes
// See buildVAO and buildProgram
enum {
	POS_ATTRIB_IDX,
	NORMAL_ATTRIB_IDX,
	TEXCOORD_ATTRIB_IDX
};

#ifndef NULL
#define NULL 0
#endif

#define BUFFER_OFFSET(i) ((char *)NULL + (i))

@interface OpenGLRenderer ()
{
    GLuint _defaultFBOName;
    
    GLuint _viewWidth;
    GLuint _viewHeight;
    
    GLboolean _useVBOs;
}
@end

@implementation OpenGLRenderer


- (void) resizeWithWidth:(GLuint)width AndHeight:(GLuint)height
{
	glViewport(0, 0, width, height);

	_viewWidth = width;
	_viewHeight = height;

	// Update ALL entries in the game's screen dimension arrays with actual view size
	// This ensures gl_ChangeFOV() uses correct dimensions for glViewport
	// regardless of which videomode is selected
	for (int i = 0; i < 5; i++) {
		ScreenX[i] = (int)width;
		ScreenY[i] = (int)height;
	}
	NSLog(@"Updated game screen dimensions to %dx%d for all video modes", (int)width, (int)height);
}

- (void) render
{
	// Ensure viewport and screen dimensions are correct before rendering
	// This fixes the issue where initial values are wrong during startup
	int w = (int)_viewWidth;
	int h = (int)_viewHeight;

	// If view dimensions not set yet, calculate from visible screen
	if (w <= 100 || h <= 100) {
		NSRect visibleRect = [[NSScreen mainScreen] visibleFrame];
		CGFloat padding = 40.0;
		CGFloat maxWidth = visibleRect.size.width - padding;
		CGFloat maxHeight = visibleRect.size.height - padding;

		// Maintain 16:9 aspect ratio
		CGFloat targetAspect = 16.0 / 9.0;
		if (maxWidth / maxHeight > targetAspect) {
			maxWidth = maxHeight * targetAspect;
		} else {
			maxHeight = maxWidth / targetAspect;
		}
		w = (int)maxWidth;
		h = (int)maxHeight;
	}

	if (w > 100 && h > 100) {
		glViewport(0, 0, w, h);
		for (int i = 0; i < 5; i++) {
			ScreenX[i] = w;
			ScreenY[i] = h;
		}
	}

	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// Use the program for rendering our character
	//glUseProgram(_characterPrgName);

	loopGame();
}






static GLsizei GetGLTypeSize(GLenum type)
{
	switch (type) {
		case GL_BYTE:
			return sizeof(GLbyte);
		case GL_UNSIGNED_BYTE:
			return sizeof(GLubyte);
		case GL_SHORT:
			return sizeof(GLshort);
		case GL_UNSIGNED_SHORT:
			return sizeof(GLushort);
		case GL_INT:
			return sizeof(GLint);
		case GL_UNSIGNED_INT:
			return sizeof(GLuint);
		case GL_FLOAT:
			return sizeof(GLfloat);
	}
	return 0;
}


/*
-(GLuint) buildTexture:(demoImage*) image
{
	GLuint texName;
	
	// Create a texture object to apply to model
	glGenTextures(1, &texName);
	glBindTexture(GL_TEXTURE_2D, texName);
	
	// Set up filter and wrap modes for this texture object
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	
	// Indicate that pixel rows are tightly packed 
	//  (defaults to stride of 4 which is kind of only good for
	//  RGBA or FLOAT data types)
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	
	// Allocate and load image data into texture
	glTexImage2D(GL_TEXTURE_2D, 0, image->format, image->width, image->height, 0,
				 image->format, image->type, image->data);

	// Create mipmaps for this texture for better image quality
	glGenerateMipmap(GL_TEXTURE_2D);
	
	GetGLError();
	
	return texName;
}
*/


-(void) deleteFBOAttachment:(GLenum)attachment
{    
    GLint param;
    GLuint objName;
	
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, attachment,
                                          GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,
                                          &param);
	
    if(GL_RENDERBUFFER == param)
    {
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, attachment,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,
                                              &param);
		
        objName = ((GLuint*)(&param))[0];
        glDeleteRenderbuffers(1, &objName);
    }
    else if(GL_TEXTURE == param)
    {
        
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, attachment,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,
                                              &param);
		
        objName = ((GLuint*)(&param))[0];
        glDeleteTextures(1, &objName);
    }
    
}

-(void) destroyFBO:(GLuint)fboName
{ 
	if(0 == fboName)
	{
		return;
	}
    
    glBindFramebuffer(GL_FRAMEBUFFER, fboName);

    GLint maxColorAttachments = 1;
	

	// OpenGL ES 2.0 has only 1 attachment.
	// There are many possible attachments on OpenGL  os OSX so we query
    // how many below so that we can delete all attached renderbuffers
	#if !TARGET_IOS
	glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &maxColorAttachments);
	#endif
	
	GLint colorAttachment;
	
	// For every color buffer attached
    for(colorAttachment = 0; colorAttachment < maxColorAttachments; colorAttachment++)
    {
		// Delete the attachment
		[self deleteFBOAttachment:(GL_COLOR_ATTACHMENT0+colorAttachment)];
	}
	
	// Delete any depth or stencil buffer attached
    [self deleteFBOAttachment:GL_DEPTH_ATTACHMENT];
	
    [self deleteFBOAttachment:GL_STENCIL_ATTACHMENT];
	
    glDeleteFramebuffers(1,&fboName);
}

-(GLuint) buildFBOWithWidth:(GLuint)width andHeight:(GLuint)height
{
	GLuint fboName;
	
	GLuint colorTexture;
	
	// Create a texture object to apply to model
	glGenTextures(1, &colorTexture);
	glBindTexture(GL_TEXTURE_2D, colorTexture);
	
	// Set up filter and wrap modes for this texture object
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Mipmap generation is not accelerated on iOS so we cannot enable trilinear filtering
#if TARGET_IOS
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
#else
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
#endif
	
	// Allocate a texture image with which we can render to
	// Pass NULL for the data parameter since we don't need to load image data.
	//     We will be generating the image by rendering to this texture
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 
				 width, height, 0,
				 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	
	GLuint depthRenderbuffer;
	glGenRenderbuffers(1, &depthRenderbuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, depthRenderbuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, width, height);
	
	glGenFramebuffers(1, &fboName);
	glBindFramebuffer(GL_FRAMEBUFFER, fboName);	
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRenderbuffer);
	
	if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		NSLog(@"failed to make complete framebuffer object %x", glCheckFramebufferStatus(GL_FRAMEBUFFER));
		[self destroyFBO:fboName];
		return 0;
	}
	
	GetGLError();
	
	return fboName;
}

- (id) initWithDefaultFBO: (GLuint) defaultFBOName
{
	if((self = [super init]))
	{
		NSLog(@"%s %s", glGetString(GL_RENDERER), glGetString(GL_VERSION));
		
		_defaultFBOName = defaultFBOName;
		_viewWidth = 100;
		_viewHeight = 100;
		_useVBOs = USE_VERTEX_BUFFER_OBJECTS;
	}
	
	return self;
}

- (void) readyRenderer
{
	char cwd[1024];
	if (getcwd(cwd, sizeof(cwd)) != NULL) {
		NSLog(@"Current working directory before initGame: %s", cwd);
	}

	// Set screen dimensions BEFORE initGame() based on visible frame (excluding dock/menu bar)
	// This ensures gl_ChangeFOV() uses correct dimensions during initialization
	NSRect visibleRect = [[NSScreen mainScreen] visibleFrame];
	CGFloat backingScale = [[NSScreen mainScreen] backingScaleFactor];
	CGFloat titleBarHeight = 22.0;
	CGFloat padding = 20.0;

	CGFloat maxWidth = visibleRect.size.width - padding * 2;
	CGFloat maxHeight = visibleRect.size.height - titleBarHeight - padding * 2;

	// Maintain 16:9 aspect ratio
	CGFloat targetAspect = 16.0 / 9.0;
	CGFloat windowWidth = maxWidth;
	CGFloat windowHeight = maxHeight;
	CGFloat currentAspect = windowWidth / windowHeight;

	if (currentAspect > targetAspect) {
		windowWidth = windowHeight * targetAspect;
	} else {
		windowHeight = windowWidth / targetAspect;
	}

	// Use point dimensions (not pixels) to match window size
	int screenWidth = (int)windowWidth;
	int screenHeight = (int)windowHeight;

	NSLog(@"Screen calc: visible=%.0fx%.0f, final=%dx%d (scale=%.1f)",
		  visibleRect.size.width, visibleRect.size.height, screenWidth, screenHeight, backingScale);

	// Set viewport and screen dimensions BEFORE game init
	glViewport(0, 0, screenWidth, screenHeight);
	for (int i = 0; i < 5; i++) {
		ScreenX[i] = screenWidth;
		ScreenY[i] = screenHeight;
	}
	_viewWidth = screenWidth;
	_viewHeight = screenHeight;

	NSLog(@"=== BEFORE initGame ===");
	NSLog(@"visibleFrame: %.0fx%.0f, calculated: %dx%d",
		   visibleRect.size.width, visibleRect.size.height, screenWidth, screenHeight);
	NSLog(@"Set glViewport and ScreenX/ScreenY to %dx%d", screenWidth, screenHeight);

	initGame();

	NSLog(@"=== AFTER initGame ===");
}

- (void) cleanupRenderer
{
	[self destroyFBO:_defaultFBOName];
	cleanupGame();
}

- (void) dealloc
{
	//[self cleanupRenderer];
	[super dealloc];
}

@end
