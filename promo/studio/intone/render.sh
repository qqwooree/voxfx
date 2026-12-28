# render.sh <page.html> <sound.wav> <out.mp4>      in the folder with the page, the fonts and the window pictures w/
P=$(dirname "$0"); d=fr_$(basename "$3" .mp4); for k in 0 1 2 3; do node "$P/film.js" "$1" "$d" $k 4 & done; wait
ffmpeg -loglevel error -y -framerate 60 -i "$d/%05d.jpg" -i "$2" -c:v libx264 -preset medium -crf 18 -pix_fmt yuv420p -vf "scale=in_color_matrix=bt601:in_range=pc:out_color_matrix=bt709:out_range=tv" -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv -c:a aac -b:a 256k -shortest -movflags +faststart "$3"; ls "$d" | wc -l; ls -la "$3"
