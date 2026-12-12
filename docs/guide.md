# Flux Lab — Follow a number

[Build Flux](../README.md#build) and open Flux.exe. Keep Recall.safetensors beside it. The examples below use the default sentence and weights.

## First five minutes

1. Start in Read the axes. A tensor is an array of numbers. Shape [6,8] means six rows of eight numbers. In this view rows are words, columns are learned features. Indices start at zero. Pick a green result on the right. Blue and orange show the two numbers it read. Hover for more digits.
2. Open Broadcast lab. With Column selected, click 42 in the bottom right. A[2,3] holds 12 and B[2,0] holds 30. Their sum is 42. Click 41 to its left. A changes to 11 and B stays 30. Why? B has only one column. Every output in row 2 reads B[2,0]. The highlighted strip shows all those uses.
3. Switch to Row. Predict which number stays put when you move down. Try Scalar, then Cross. In Cross, a column plus a row produces a whole grid. In Batch, change the batch and watch B stay fixed. Mismatch shows why you cannot add [3,4] and [2,4]. Align from the right. Equal lengths match, a length of one can be reused, and missing axes on the left act like ones.
4. Open Reduce a row, then Reuse the mean. A reduction combines eight numbers into one. Broadcasting lets the next operation read that same number eight times. Subtracting the mean makes each row sum to nearly zero. Rounded display values may leave a small remainder.
5. Open Project Q and press Play terms. The @ sign means matrix multiplication. For [6,8] @ [8,8], follow a row of the first matrix and a column of the second. Each step multiplies one pair at index k and adds it to a running total. The result uses all eight pairs. In elementwise multiplication, one output uses one pair.
6. Choose Trace inputs to follow the result to its sources or Inspect in 3D to locate it in the original model. In the main 3D view J opens lessons and O opens the model inspector. Esc returns to 3D. Use arrows to change lessons. G opens the architecture builder. Custom graphs only show applicable lessons. Use the default graph for all 17.

![Project Q highlighting the first product](images/query.png)

## When do two words interact?

Q, K and V each read the same normalized input through separate weights. At this point the output for a word still depends only on that word and its position. In Compare tokens, the axes change meaning. The score at [2,1] compares the query of word 2 with the key of word 1. A transpose here means pairing two rows feature by feature. Each head reads four of the eight features.

Scale, mask and softmax turn those comparisons into weights. In Mix values, k now ranges over source tokens. Each result is a sum of attention weight times value feature. A large weight alone cannot tell you whether a head changes the final answer. The value, later projections and skip connections all matter.

Backward reuse shows the reverse operation. If y[i,j] = x[i,j] - mean[i,0], each y contributes its incoming gradient times -1 to the same mean. Add those contributions. This is only the mean branch of the derivative. The direct path from x to y also contributes to the full gradient of x.

## Experiment with real trained weights

Larger models opens Flux Recall, a six-block, 2,368,896-parameter decoder trained on randomly paired animals and colors. It specializes in retrieval. Each layer has 6 query heads sharing 2 key/value heads, width 192 and a 512-unit gated feed-forward network.

* Read cat red dog blue bird green cat as three facts and a question. Choose Ask about bird. The first six token positions stay the same. Compare the last attention row. The causal mask keeps the first six rows independent of the question.
* Return to Ask about cat. Select layer 2 and head 1 in Attention weights. Mute it. This zeros the head's mixed features at every token just before output projection. The attention weights and pre-intervention Mix values in that layer remain visible. Inspect the changed prediction and later layers. Restore all heads. For this example the absolute change in the red logit was about 0.218, the largest among 36 single-head tests. A logit is a score before softmax. A large score change can yield a small probability change when the probability is already near one.
* Click Edit. Ctrl+A clears the field. Enter fox gold bear gray fox and press Enter. Try two to five distinct pairs. Animals are cat dog bird fox bear frog horse mouse duck fish wolf lion. Colors are red blue green black white yellow pink brown gray purple orange gold.
* Click a matrix cell. Projection views show its learned weight times input. Use Prev k, Next k or the horizontal slider. The plus and minus controls beside the title change head or feature page. Layer and head selectors start at 1. Tensor indices start at 0. Color intensity rescales to the visible page. A displayed 0.00 can be a tiny positive weight. Future columns are exactly zero.
* Final norm shows the last layer. The last normalized row is dotted with every embedding row to get vocabulary scores. The sidebar shows the eight most probable next tokens. The model inspector runs forward inference and interventions. Use the small 3D model for full scalar ancestry, source viewing, architecture editing, backward replay and SGD.

## Optional Qwen2.5 models

The download scripts request the official base model.safetensors and vocab.json from https://huggingface.co/Qwen/Qwen2.5-0.5B or https://huggingface.co/Qwen/Qwen2.5-1.5B and check the weight file SHA-256. Run Get-Qwen-0.5B.cmd (about 1 GB) or Get-Qwen-1.5B.cmd (about 3.1 GB). Select Larger models, Open checkpoint, then the downloaded model.safetensors. You can also supply the official files yourself. Use only trusted original single-file BF16 weights. No GGUF, shards or quantized formats.

The loader targets these two architectures. Their official weights could not be downloaded in the build environment, so this path remains unverified. Only Recall weights are included. Native CPU inference maps BF16 weights and accumulates in FP32. Large passes may pause the UI. The inspector limits prompts to 24 tokens. Qwen accepts space-separated #IDs or simple words matching single entries in vocab.json. It has no full BPE tokenizer or chat template. Prefer exact token IDs. Unrecognized display tokens appear as IDs.

## Reproduce

Run Flux.exe --test from the repository root and read checks.txt. The --capture-school option runs a hidden OpenGL smoke test and writes school.txt and a raw frame. See [Builder and traces](builder.md) for the main workspace. train_recall.py requires CUDA PyTorch and NumPy and overwrites the weights and reference logits, so use a separate copy. It trains with next-color cross entropy and an auxiliary first-layer preceding-animal objective. [training.txt](training.txt) records the run. Fresh examples are sampled from the same generator and can overlap the training set. The included numerical comparison checks all 27 final logits on one prompt against PyTorch after BF16 weight rounding.
