const fs=require("node:fs");
eval(fs.readFileSync("design/reference/render.html","utf8").split("// 3D noise")[1].split("\n").slice(1).join("\n").split("const t3")[0]+';fs.writeFileSync("design/work/noise.raw",data)')
