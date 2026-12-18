// Run with swift tools/macos/probe.swift. No game data or window required.
import AppKit
import GameController
import Metal

for screen in NSScreen.screens {
    print("Display", screen.frame.size, "backing scale", screen.backingScaleFactor)
}
RunLoop.current.run(until: Date(timeIntervalSinceNow: 1))
print("Controllers", GCController.controllers().map { $0.productCategory })
guard let gpu = MTLCreateSystemDefaultDevice(), let queue = gpu.makeCommandQueue() else {
    fatalError("No Metal device or command queue")
}
print(gpu.name, "unified memory", gpu.hasUnifiedMemory)

// Exercise the RGBA upload, nearest sampling and readback a presentation
// backend needs. This deliberately does not substitute for the GS renderer.
let source = """
#include <metal_stdlib>
using namespace metal;
kernel void scale2x(texture2d<float, access::read> input [[texture(0)]],
                    texture2d<float, access::write> output [[texture(1)]],
                    uint2 p [[thread_position_in_grid]]) {
    output.write(input.read(p / 2), p);
}
"""
let library = try gpu.makeLibrary(source: source, options: nil)
let pipeline = try gpu.makeComputePipelineState(function: library.makeFunction(name: "scale2x")!)
func texture(_ factor: Int) -> MTLTexture {
    let d = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba8Unorm,
        width: 640 * factor, height: 448 * factor, mipmapped: false)
    d.storageMode = .shared
    d.usage = [.shaderRead, .shaderWrite]
    return gpu.makeTexture(descriptor: d)!
}
let input = texture(1), output = texture(2)
let data = (0..<(640 * 448)).map { UInt32($0) | 0xff000000 }
data.withUnsafeBytes {
    input.replace(region: MTLRegionMake2D(0, 0, 640, 448), mipmapLevel: 0,
                  withBytes: $0.baseAddress!, bytesPerRow: 640 * 4)
}
let cmd = queue.makeCommandBuffer()!
let encoder = cmd.makeComputeCommandEncoder()!
encoder.setComputePipelineState(pipeline)
encoder.setTexture(input, index: 0)
encoder.setTexture(output, index: 1)
encoder.dispatchThreadgroups(MTLSize(width: 80, height: 56, depth: 1),
                             threadsPerThreadgroup: MTLSize(width: 16, height: 16, depth: 1))
encoder.endEncoding()
cmd.commit()
cmd.waitUntilCompleted()
precondition(cmd.status == .completed)
var pixels = [UInt32](repeating: 0, count: 1280 * 896)
pixels.withUnsafeMutableBytes {
    output.getBytes($0.baseAddress!, bytesPerRow: 1280 * 4,
                    from: MTLRegionMake2D(0, 0, 1280, 896), mipmapLevel: 0)
}
for i in pixels.indices {
    precondition(pixels[i] == data[(i / 2560) * 640 + (i % 1280) / 2])
}
print("Metal RGBA round trip passed", pixels.count, "pixels")
