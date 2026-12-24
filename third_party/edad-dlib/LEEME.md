# edad.onnx

`dnn_age_predictor_v1` de Cydral Technology, publicado en `davisking/dlib-models` con licencia CC0 1.0
(dominio público, se puede usar en un producto que se vende). ResNet-10, entra una cara de 64x64 y sale
la probabilidad de cada edad, de 0 a 80.

Lo usa «Ocultar rostros» en «solo chicos» (`src/core/rostros/SeVe.hpp`). Con chicos se equivoca seguido:
por eso no alcanza con lo que diga una vez.

Cómo se hizo este archivo:

1. `dnn_age_predictor_v1.dat.bz2` (sha256 f6b38fbbf3177d93f94ff4f40a8cbedf8d96aa75d730c75bda3fcf5e794c1769),
   abierto con la red del ejemplo que lo acompaña y volcado con `dlib::net_to_xml`.
2. `convertir.py red.xml edad.onnx`. Da lo mismo que dlib (diferencia menor a 0,000001).
3. Pasado a enteros de 8 bits con `onnxruntime.quantization.quantize_static` (QDQ, por canal, 150 caras de
   los videos de muestra de Intel, CC BY 4.0). Tarda 0,4 ms en vez de 11; la diferencia típica es 0,004.
