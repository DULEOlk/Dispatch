Commission UI Clean Transparent Pack

重要：
- Background/OpenBook_Background.png 是整张书本背景，本身就是矩形背景，不需要透明。
- Transparent_Buttons_Icons 内的按钮、页签、图标、纸条外围均为真正透明。
- 此包已删除 Original_Crops，避免误导入带棕色背景的版本。

UE5 导入建议：
1. 只导入 Transparent_Buttons_Icons 文件夹中的按钮和图标。
2. 打开纹理，确认 Alpha 通道外围为黑色。
3. Compression Settings：UserInterface2D (RGBA)
4. Texture Group：UI
5. Mip Gen Settings：NoMipmaps
6. Filter：Nearest
7. UMG Image/Button 的颜色透明度保持白色，不要使用不透明材质覆盖 Alpha。
