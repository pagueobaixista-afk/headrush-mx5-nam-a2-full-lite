-- MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
-- Tynder (antes Grind CO; motor no lugar do Anxiety OD): banco metal moderno de 8 presets (nomes desde 08/12: Iron Tight, Wall of Grind, Razor Clank, Molten Core, Rusted Edge, Low Snarl, Steel Bite, Black Tar), todos no mesmo volume (~+7,5 dB sobre o DI desde o corte de 08/12).
-- Uma vez so; nao sobrescreve preset do usuario com o mesmo nome ou id. Demais presets intocados.
begin immediate;
insert into blocks(id,type,name,content,is_readonly) select v.column1,'ANXIETY OD',v.column2,v.column3,0 from (values
('7a036357-3987-5cb6-9081-a50697c4af32', 'TY 01 Iron Tight', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":80},"Hi-Lo":{"state":false,"type":1},"Level":{"type":0,"value":57},"Tone":{"type":0,"value":90}}}},"info":{"version":"1.0.9"}}'),
('b3926a8b-fc47-530c-9041-dc1b73531222', 'TY 02 Wall of Grind', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":100},"Hi-Lo":{"state":false,"type":1},"Level":{"type":0,"value":50},"Tone":{"type":0,"value":85}}}},"info":{"version":"1.0.9"}}'),
('aa714b52-24e1-542c-b603-7dec004dcc7c', 'TY 03 Razor Clank', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":80},"Hi-Lo":{"state":true,"type":1},"Level":{"type":0,"value":52},"Tone":{"type":0,"value":100}}}},"info":{"version":"1.0.9"}}'),
('a17774bf-7122-505a-b7af-d50d806ab0d0', 'TY 04 Molten Core', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":100},"Hi-Lo":{"state":true,"type":1},"Level":{"type":0,"value":47},"Tone":{"type":0,"value":75}}}},"info":{"version":"1.0.9"}}'),
('a62ece43-e02b-5d02-a6ca-57553478fcd8', 'TY 05 Rusted Edge', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":65},"Hi-Lo":{"state":true,"type":1},"Level":{"type":0,"value":57},"Tone":{"type":0,"value":90}}}},"info":{"version":"1.0.9"}}'),
('51fae8c4-3ac3-5ae7-96c6-c34c26dca4b7', 'TY 06 Low Snarl', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":55},"Hi-Lo":{"state":false,"type":1},"Level":{"type":0,"value":69},"Tone":{"type":0,"value":80}}}},"info":{"version":"1.0.9"}}'),
('aa668f31-6100-59e3-bb3c-a1df039a22b4', 'TY 07 Steel Bite', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":55},"Hi-Lo":{"state":true,"type":1},"Level":{"type":0,"value":62},"Tone":{"type":0,"value":100}}}},"info":{"version":"1.0.9"}}'),
('763b2ca6-b13b-5c7c-9ef3-a791b0572284', 'TY 08 Black Tar', '{"data":{"Anxiety OD":{"childorder":["Level","Drive","Tone","Hi-Lo"],"children":{"Drive":{"type":0,"value":90},"Hi-Lo":{"state":false,"type":1},"Level":{"type":0,"value":52},"Tone":{"type":0,"value":50}}}},"info":{"version":"1.0.9"}}')) v
where not exists (select 1 from settings where name='mx5_grindco_bank_v1') and not exists
  (select 1 from blocks b where b.id=v.column1 or (b.type='ANXIETY OD' and upper(b.name)=upper(v.column2)));
insert or ignore into settings(id,name,value) values('258a6a52-175a-50a3-ab3c-dab5a6d00adb','mx5_grindco_bank_v1','1');
commit;
