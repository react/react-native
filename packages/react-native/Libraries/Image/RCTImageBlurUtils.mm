/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTImageBlurUtils.h>

UIImage *RCTBlurredImageWithRadius(UIImage *inputImage, CGFloat radius)
{
  CGImageRef imageRef = inputImage.CGImage;
  CGFloat imageScale = inputImage.scale;
  UIImageOrientation imageOrientation = inputImage.imageOrientation;

  // Image must be nonzero size and radius must be finite and positive
  if (imageRef == nullptr || CGImageGetWidth(imageRef) == 0 || CGImageGetHeight(imageRef) == 0 ||
      !isfinite(radius) || radius <= 0) {
    return inputImage;
  }

  // convert to ARGB if it isn't
  if (CGImageGetBitsPerPixel(imageRef) != 32 || (((CGImageGetBitmapInfo(imageRef) & kCGBitmapAlphaInfoMask)) == 0u)) {
    UIGraphicsImageRendererFormat *const rendererFormat = [UIGraphicsImageRendererFormat defaultFormat];
    rendererFormat.scale = inputImage.scale;
    UIGraphicsImageRenderer *const renderer = [[UIGraphicsImageRenderer alloc] initWithSize:inputImage.size
                                                                                     format:rendererFormat];

    imageRef = [renderer imageWithActions:^(UIGraphicsImageRendererContext *_Nonnull context) {
                 [inputImage drawAtPoint:CGPointZero];
               }].CGImage;
    if (imageRef == nullptr) {
      return inputImage;
    }
  }

  vImage_Buffer buffer1;
  vImage_Buffer buffer2;
  buffer1.width = buffer2.width = CGImageGetWidth(imageRef);
  buffer1.height = buffer2.height = CGImageGetHeight(imageRef);
  buffer1.rowBytes = buffer2.rowBytes = CGImageGetBytesPerRow(imageRef);
  size_t bytes = 0;
  if (__builtin_mul_overflow(buffer1.rowBytes, buffer1.height, &bytes) || bytes == 0) {
    return inputImage;
  }
  buffer1.data = malloc(bytes);
  if (buffer1.data == nullptr) {
    return inputImage;
  }
  buffer2.data = malloc(bytes);
  if (buffer2.data == nullptr) {
    free(buffer1.data);
    return inputImage;
  }

  // A description of how to compute the box kernel width from the Gaussian
  // radius (aka standard deviation) appears in the SVG spec:
  // http://www.w3.org/TR/SVG/filters.html#feGaussianBlurElement
  double rawBoxSize = floor((radius * imageScale * 3 * sqrt(2 * M_PI) / 4 + 0.5) / 2);
  if (!isfinite(rawBoxSize) || rawBoxSize < 1.0) {
    free(buffer1.data);
    free(buffer2.data);
    return inputImage;
  }
  const double maxBoxSize = 1023.0;
  uint32_t boxSize = (uint32_t)(rawBoxSize > maxBoxSize ? maxBoxSize : rawBoxSize);
  boxSize |= 1; // Ensure boxSize is odd

  // create temp buffer
  vImage_Error tempBufferSize = vImageBoxConvolve_ARGB8888(
      &buffer1, &buffer2, NULL, 0, 0, boxSize, boxSize, NULL, kvImageGetTempBufferSize | kvImageEdgeExtend);
  if (tempBufferSize <= 0) {
    free(buffer1.data);
    free(buffer2.data);
    return inputImage;
  }
  void *tempBuffer = malloc(tempBufferSize);
  if (tempBuffer == nullptr) {
    free(buffer1.data);
    free(buffer2.data);
    return inputImage;
  }

  // copy image data
  CFDataRef dataSource = CGDataProviderCopyData(CGImageGetDataProvider(imageRef));
  if (dataSource == NULL) {
    free(buffer1.data);
    free(buffer2.data);
    free(tempBuffer);
    return inputImage;
  }
  const UInt8 *sourceBytes = CFDataGetBytePtr(dataSource);
  CFIndex sourceLength = CFDataGetLength(dataSource);
  if (sourceBytes == NULL || sourceLength < 0 || (size_t)sourceLength < bytes) {
    CFRelease(dataSource);
    free(buffer1.data);
    free(buffer2.data);
    free(tempBuffer);
    return inputImage;
  }
  memcpy(buffer1.data, sourceBytes, bytes);
  CFRelease(dataSource);

  // perform blur
  vImageBoxConvolve_ARGB8888(&buffer1, &buffer2, tempBuffer, 0, 0, boxSize, boxSize, NULL, kvImageEdgeExtend);
  vImageBoxConvolve_ARGB8888(&buffer2, &buffer1, tempBuffer, 0, 0, boxSize, boxSize, NULL, kvImageEdgeExtend);
  vImageBoxConvolve_ARGB8888(&buffer1, &buffer2, tempBuffer, 0, 0, boxSize, boxSize, NULL, kvImageEdgeExtend);

  // free buffers
  free(buffer2.data);
  free(tempBuffer);

  // create image context from buffer
  CGContextRef ctx = CGBitmapContextCreate(
      buffer1.data,
      buffer1.width,
      buffer1.height,
      8,
      buffer1.rowBytes,
      CGImageGetColorSpace(imageRef),
      CGImageGetBitmapInfo(imageRef));
  if (ctx == NULL) {
    free(buffer1.data);
    return inputImage;
  }

  // create image from context
  CGImageRef blurredImageRef = CGBitmapContextCreateImage(ctx);
  if (blurredImageRef == NULL) {
    CGContextRelease(ctx);
    free(buffer1.data);
    return inputImage;
  }
  UIImage *outputImage = [UIImage imageWithCGImage:blurredImageRef scale:imageScale orientation:imageOrientation];
  CGImageRelease(blurredImageRef);
  CGContextRelease(ctx);
  free(buffer1.data);
  return outputImage;
}
