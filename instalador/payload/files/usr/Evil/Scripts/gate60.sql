-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
-- v9.6: gate do NAM A2 Pro passa a ser aplicado 30 dB abaixo do valor guardado (antes 10 dB). Migracao unica:
--  * valor no padrao de fabrica (-30) fica como esta -> passa a valer -60 dB (o novo padrao, pedido do usuario);
--  * valor ajustado a mao (> -59, diferente de -30) sobe 20 -> continua soando igual a antes;
--  * OFF (<= -59) continua OFF. Vale para rigs (1a e 2a copia do pedal) e presets do usuario (os "NNN - ..." do sync
--    sao recriados pelo nam-sync e ficam no padrao). A marca em settings acompanha restauracoes do banco.
begin;
update rigs set content = json_set(content, '$.data.Patch.children."8-Bit Crush".children.ThresholdExp.value', min(0, json_extract(content, '$.data.Patch.children."8-Bit Crush".children.ThresholdExp.value') + 20))
 where json_valid(content) and typeof(json_extract(content, '$.data.Patch.children."8-Bit Crush".children.ThresholdExp.value')) in ('integer', 'real')
   and json_extract(content, '$.data.Patch.children."8-Bit Crush".children.ThresholdExp.value') > -59 and abs(json_extract(content, '$.data.Patch.children."8-Bit Crush".children.ThresholdExp.value') + 30) > 0.01;
update rigs set content = json_set(content, '$.data.Patch.children."8-Bit Crush 2".children.ThresholdExp.value', min(0, json_extract(content, '$.data.Patch.children."8-Bit Crush 2".children.ThresholdExp.value') + 20))
 where json_valid(content) and typeof(json_extract(content, '$.data.Patch.children."8-Bit Crush 2".children.ThresholdExp.value')) in ('integer', 'real')
   and json_extract(content, '$.data.Patch.children."8-Bit Crush 2".children.ThresholdExp.value') > -59 and abs(json_extract(content, '$.data.Patch.children."8-Bit Crush 2".children.ThresholdExp.value') + 30) > 0.01;
update blocks set content = json_set(content, '$.data."8-Bit Crush".children.ThresholdExp.value', min(0, json_extract(content, '$.data."8-Bit Crush".children.ThresholdExp.value') + 20))
 where json_valid(content) and typeof(json_extract(content, '$.data."8-Bit Crush".children.ThresholdExp.value')) in ('integer', 'real')
   and json_extract(content, '$.data."8-Bit Crush".children.ThresholdExp.value') > -59 and abs(json_extract(content, '$.data."8-Bit Crush".children.ThresholdExp.value') + 30) > 0.01 and type = '8-BIT CRUSH' and name not glob '[0-9][0-9][0-9] - *';
insert or ignore into settings(id,name,value) values('7b0f6a52-96c1-4c1e-9b1a-6a3e6f0c9a60','mx5_gate60','1');
commit;
