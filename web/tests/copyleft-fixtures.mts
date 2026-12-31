export const copyleftRoster = "microsoft gnu ibm";

export const copyleftReveal = {
  seed: 12,
  actions: `
3 setup-ibm D3 compiler
2 setup-gnu
1 setup-microsoft A1 A2 A1 B1
3 submit 29 recruit|end|end|job 1 D3|job 2|operator provisioning|end
2 distribute A2 24|end|end|end|end
1 end|march A1 A2 1
`,
};

export const copyleftMatching = {
  seed: 1,
  actions: `
1 setup-microsoft A1 A2 A1 B1
3 setup-ibm D3 compiler
2 setup-gnu
1 end|end|end
3 submit 8 recruit|end|end|job 1 D3|job 2 D3|job 1 D3 C1 1|end|end
2 distribute A2 40|end|end|end|end
1 end|march A1 A2 1
`,
};
