/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char** argv) {
  void* suite = dlopen("libskia_regression_suite.so", RTLD_NOW | RTLD_LOCAL);
  if (!suite) {
    fprintf(stderr, "Could not load Skia regression suite: %s\n", dlerror());
    return 2;
  }

  int (*run)(int, char**) = dlsym(suite, "runSkiaRegressionTests");
  if (!run) {
    fprintf(stderr, "Could not find Skia regression entry point: %s\n", dlerror());
    return 2;
  }
  return run(argc, argv);
}
