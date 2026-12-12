# Flux Lab | Builder and value traces

From the lessons, choose **3D model**. The default graph opens on a query projection.

## Trace a computation

1. On the opening query product, click **Jump to result**. You should reach Q[2,3], the fourth query feature of "sat". Press R or click Trace to inputs.
2. The header pins the result. The left list jumps between source tensors. The right list contains all contributing scalar nodes once, in reverse execution order. Zoom with the wheel, drag to orbit, right-drag to pan. Scroll either list to reveal additional entries.
3. Click A or B under the equation to follow an operand. Backspace retraces those choices. Root returns to your starting point. New root starts a smaller trace. Clicking a cube inspects it within the original trace.
4. Left and right arrows step through the list. Replay runs the dependencies toward the result, starting at the earliest dependency when launched from the root. Code opens the selected operation in the source viewer. Esc returns to the main graph at the inspected cell.
5. Save CSV exports the complete dependency graph in construction order. Each row includes its node ID, label, operation, value, operand IDs (-1 for absent), local partials, derivative of the root with respect to the node, token where relevant, and line in engine.hpp. Repeated operands appear twice, even when their wires overlap in 3D.

The default Q[2,3] trace includes 109 scalar nodes and 153 operand edges. Only position 2 contributes because projection and normalization operate row by row. Compare this with an entry from a mixed attention output. Large traces bundle wires by tensor by default. All wires draws each scalar edge and may slow rendering.

### Reading a zero

Trace follows recorded operands, including zeros, masked value paths and repeated variables. A zero derivative can occur even when a variable affected a computation. A token ID is discrete. Its derivative is defined as zero for the embedding lookup. The input sensitivity bars show the Euclidean norm of the derivative with respect to the **continuous embedding row** X[i], after position addition. They are local derivatives, not causal attribution scores. The bars display on wider windows with at least 980 pixels of 3D viewport width. The bottom derivative always uses the pinned scalar as its root, whereas ordinary Backward mode differentiates the loss.

![A query feature and the scores that consume it](images/graph.png)

## Construct a network

Press G from the main viewer. The editor opens on an editable one-head example. Each source port is on the right. Inputs A and B are on the left.

- Add a primitive from the palette. Drag a node to reposition it. Drag a cable from output to input, or click the two ports in sequence. Connecting to an occupied input replaces the previous wire. Right-click an input to disconnect it or an output to clear its outgoing wires.
- Drag the background to pan, wheel to zoom, F to fit. Select a block for its explanation. Select Scale and click Factor to cycle scaling constants. Delete removes the selected block. Ctrl+Z undoes draft edits. The two endpoints are fixed.
- Use Enter or Run in 3D to compile and execute the graph. Select a block before running to focus its output in 3D. Embeddings and Predict open the probability tensor. Use the tensor index for all intermediate arrays. B and W still replay the actual recorded construction. Source definitions remain embedded.
- 3D view leaves the running model unchanged. Original model reinstates the built-in graph. Both retain the draft. Save and Load use .flux files containing architecture, layout and scale factors. Training weights are not saved. A graph change retains current model weights, resets the training curve and saves a new experiment baseline. Reset restores the original seeded weights in the active graph.
- Every block must connect to Predict in a directed acyclic graph. The editor checks ports, shapes, disconnected blocks and cycles. Unmasked attention is intentionally allowed with a warning for experiments.
- The model has eight embedding features, sixteen vocabulary entries, and a bank of 832 learned scalars. Reusing a named projection shares its parameters. Unused banks have zero gradient. There are up to 64 graph nodes including fixed endpoints. All intermediate products, reductions, reads and derivatives use the same CPU FP64 engine. OpenGL renders the scene.

## Experiment 1 | Detect future information

Use the default sentence and seeded weights. Run One attention head and inspect the probability at [2,3] under Prediction. This is the probability assigned to "on" after "sat". Change input position 3 from "on" to "dog". The earlier probability stays unchanged. The next-word loss may still change because the target changed.

Restore the sentence and load Unmasked.flux. Repeat the measurement. On the seeded model, the probability changes from 0.0085001455 to 0.0082428563. Trace the two examples and compare input sensitivities. Repair the leak by inserting Causal mask between Scale and Softmax, then rerun.

## Experiment 2 | Build a gate

Load Gate.flux or make a graph starting with Empty path. Send Embeddings to Tanh. Feed the original embedding into A of Multiply and Tanh into B. Wire Multiply to Predict. Inspect one product and trace both operands to their shared input x. The output is x tanh(x). Check that the displayed derivative with respect to x equals tanh(x) + x (1 - tanh(x)^2). This is an example of two derivative contributions accumulating at one node.

## Rebuild and verify

Use the Visual Studio x64 developer prompt with the Windows SDK and run build.cmd. The source viewer embeds engine.hpp at compile time. Run start /wait Flux.exe --test in cmd.exe from the repository root. The command writes its results to checks.txt. The editable two-head decoder matches the original loss and all 832 weight gradients on the initial sentence. The tests also cover sequence lengths 2 through 8, sequence perturbations, trace gradients, malformed graphs, and a finite difference for a custom gate.
