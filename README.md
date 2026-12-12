<div align="center">
  <img src="docs/images/flux.png" width="126" alt="A mint green cube cat with a tensor grid and a cable for a tail">
  <h1>Flux Lab</h1>
  <p>A 3D debugger for a transformer small enough to see every multiply.</p>
  <p><a href="#build">Build</a> &nbsp;·&nbsp; <a href="docs/guide.md">Lessons</a> &nbsp;·&nbsp; <a href="docs/builder.md">Graph editor</a> &nbsp;·&nbsp; <a href="engine.hpp">Read the engine</a></p>
</div>

![Flux stepping through the eight products and running sum for one query feature](docs/images/dot.gif)

**Where did −1.23369 come from?** In `the cat sat on the mat`, that's the fourth query feature of `sat`. The short answer is one row of activations dotted with one column of weights. The longer answer takes 109 nodes and 153 edges. Press **R** on the result to walk them.

## Try breaking attention

Open **3D model**, press **G** and run **One attention head**. Look at the probability of `on` after `sat`. Now change the *next* word from `on` to `dog`. Should the prediction you just looked at change?

With the causal mask in place it stays put. Load [Unmasked.flux](Unmasked.flux) and repeat the edit. The probability moves from 0.008500 to 0.008243. That's a small difference, but it means the model can see the answer. Trace the prediction back to the word that leaked through, then wire the mask back in.

<p align="center">
  <a href="docs/images/builder.png"><img src="docs/images/builder.png" width="49%" alt="Patching together attention in the graph editor"></a>
  <a href="docs/images/trace.png"><img src="docs/images/trace.png" width="49%" alt="Inspecting the scalar dependencies of a query feature"></a>
  <br><sub>Wire a model on the left. Follow a single value back to its inputs on the right.</sub>
</p>

## Build

Windows x64, an AVX2 CPU, OpenGL and Visual Studio's **Desktop development with C++** workload with the Windows SDK. The app runs offline. Python is only needed to retrain the larger model.

```powershell
git clone https://github.com/atheljcarlton/flux-lab.git
cd flux-lab
.\build.cmd
.\Flux.exe
```

Flux opens in the lessons. In **Project Q**, click an output cell and press **Play terms**. The blue and orange cells move together as the sum grows. **Inspect in 3D** takes you to that same value in the graph.

| In the 3D view | Action |
| --- | --- |
| W | Replay construction of the selected tensor |
| R | Trace a scalar to its inputs |
| V | Open the C++ that produced the tensor |
| 1 / 2 / 3 | Forward pass, backpropagation, SGD |
| G / J / O | Graph editor, lessons, larger models |

## Two ways to look inside

The **832-parameter decoder** records a scalar tape in [engine.hpp](engine.hpp). Each node stores its operands and local derivatives. [construction.hpp](construction.hpp) replays the writes in execution order. [ancestry.hpp](ancestry.hpp) walks the same tape from any chosen root, so you can differentiate a query feature just as easily as the loss.

**Recall** has 2,368,896 parameters. Keeping every scalar operation around gets expensive, so [inference.hpp](inference.hpp) maps the BF16 checkpoint, runs projections with AVX2 and keeps the intermediate tensors for each of six blocks. You can inspect individual dot-product terms and mute one head before the output projection.

![Recall showing which earlier tokens the last cat attends to](docs/images/recall.png)

Try `cat red dog blue bird green cat`. The model predicts `red`. Change the last word to `bird` and it predicts `green`. Switch back and mute layer 2, head 1. How much did the probability move? A bright square in the attention map alone won't tell you.

[Training script](train_recall.py) · [Training log](docs/training.txt) · [Optional Qwen2.5 loader and limitations](docs/guide.md#optional-qwen25-models)

## Checks

```powershell
Start-Process .\Flux.exe -ArgumentList '--test' -Wait -NoNewWindow
Get-Content checks.txt
```

The test runs without opening the viewer. It checks gradients against finite differences, replays 552 dot products, tests the causal mask and compares all 27 Recall logits against a [PyTorch reference](reference.txt) for the cat prompt. The last line should read `PASS`.
