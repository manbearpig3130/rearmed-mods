#!/usr/bin/env python3
# Exports htdemucs_6s's network core as it is (htcore.Core, the stock code) to the ONNX model Linux's rs-stems runs in
# ONNX Runtime on the CPU: fp32, one 7.8 s segment, and the Core ML model's inputs and outputs (convert.py), so
# rs-stems feeds both alike: x (1, 4, 336, 2048) in (time, frequency) order and xt (1, 2, 64, 5376) folded into 64
# rows; x_out (1, 24, 336, 2048) and xt_out (1, 12, 64, 5376). The export is checked against PyTorch in ONNX Runtime.
#
# usage: export_onnx.py OUT.onnx    (stems/install.sh takes build/stems/htdemucs_6s.onnx by default on Linux)
#
# It needs torch, demucs, onnx and onnxruntime (stems/convert/README.md).
import argparse
import os
import time
import warnings

# ONNX Runtime has Microsoft's telemetry on by default (a device ID and events, sent over HTTPS): off before it loads
os.environ["ORT_DISABLE_TELEMETRY"] = "1"

import torch
import torch.nn as nn

import htcore

warnings.filterwarnings("ignore")


class Folded(nn.Module):
    """htcore.Core with the Core ML model's layouts: the transposes and the fold inside the model."""

    def __init__(self, model):
        super().__init__()
        self.core = htcore.Core(model)

    def forward(self, x, xt):
        x_out, xt_out = self.core(x.transpose(2, 3), htcore.unfold_time(xt))
        return x_out.transpose(2, 3), htcore.fold_time(xt_out)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out", help="the .onnx to write")
    args = ap.parse_args()
    torch.backends.mha.set_fastpath_enabled(False)  # its fused attention has no ONNX form
    model = htcore.load_model()
    net = Folded(model).eval()
    torch.manual_seed(0)
    x = torch.randn(1, 4, 336, 2048)
    xt = htcore.fold_time(torch.randn(1, 2, htcore.SEG))
    t = time.perf_counter()
    with torch.no_grad():
        ref = net(x, xt)
        torch.onnx.export(net, (x, xt), args.out, input_names=["x", "xt"], output_names=["x_out", "xt_out"],
                          opset_version=17, dynamo=False)
    print(f"exported in {time.perf_counter() - t:.1f} s: {args.out}, {os.path.getsize(args.out) / 1e6:.0f} MB",
          flush=True)

    import numpy as np
    import onnxruntime as ort

    sess = ort.InferenceSession(args.out, providers=["CPUExecutionProvider"])
    out = sess.run(None, {"x": x.numpy(), "xt": xt.numpy()})
    for name, a, b in (("x_out", ref[0].numpy(), out[0]), ("xt_out", ref[1].numpy(), out[1])):
        assert a.shape == b.shape, (name, a.shape, b.shape)
        snr = 10 * np.log10((a.astype(np.float64) ** 2).sum() / max(((a - b).astype(np.float64) ** 2).sum(), 1e-30))
        print(f"{name} {tuple(b.shape)}: ONNX Runtime against PyTorch {snr:.1f} dB, max diff {np.abs(a - b).max():.2e}")


if __name__ == "__main__":
    main()
